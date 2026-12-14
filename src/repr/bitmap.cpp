#include <string.h>
#include <ctype.h>
#include "bitmap.h"
#include "alloc.h"

#define RAWBUF_SIZE 21200u      /* (640-1)*11+1 source pixels of 3 bytes, plus slack */

unsigned char far *bm_rawbuf(void)
{
    static unsigned char far *buf = 0;
    if (!buf) buf = (unsigned char far *)farmalloc((unsigned long)RAWBUF_SIZE);
    if (!buf) image_error = "Not enough memory";
    return buf;
}

Bitmap::Bitmap(int bytes_per_pixel)
{
    w = 0; h = 0; bpp = bytes_per_pixel; handle = 0;
    strcpy(name, "NEW");
    file[0] = 0;
    is_new = 1;
}

Bitmap::~Bitmap()
{
    store_free(handle);
}

int Bitmap::alloc(int w_, int h_)
{
    unsigned hd = store_alloc((unsigned long)w_ * h_ * bpp);
    if (!hd) return 0;
    store_free(handle);
    handle = hd;
    w = w_; h = h_;
    return 1;
}

int Bitmap::rotate(int clockwise)
{
    int t;
    unsigned nh = store_rotate(handle, w, h, bpp, clockwise);
    if (!nh) return 0;
    store_free(handle);
    handle = nh;
    t = w; w = h; h = t;
    return 1;
}

void Bitmap::set_file(const char *path)
{
    const char *p = path, *q;
    int n = 0, m = 0;
    for (q = path; *q; q++)
        if (*q == '\\' || *q == '/' || *q == ':') p = q + 1;
    while (p[m] && m < 12) { file[m] = (char)toupper(p[m]); m++; }
    file[m] = 0;
    while (p[n] && p[n] != '.' && n < 8) { name[n] = (char)toupper(p[n]); n++; }
    name[n] = 0;
    if (n == 0) strcpy(name, "NEW");
    is_new = 0;
}

int Bitmap::apply_table(const unsigned char far *table, int x0, int y0, int x1, int y1, Undo &u)
{
    int rw = x1 - x0 + 1, rh = y1 - y0 + 1;
    if (!store_rect_changes(handle, w, bpp, x0, y0, rw, rh, table))
        return 0;                                           /* the previous undo stays valid */
    store_backup_rect(u, handle, w, bpp, x0, y0, rw, rh);   /* may fail: undo is then empty */
    store_remap_rect(handle, w, bpp, x0, y0, rw, rh, table);
    return u.valid ? 1 : 2;
}

int undo_apply(Bitmap &bm, Undo &u)
{
    if (!u.valid) return 0;
    if (u.rot) {                                    /* last action was a rotation: turn back */
        if (!bm.rotate(u.rot < 0)) return -1;
        undo_clear(u);
        return 1;
    }
    store_restore_rect(u, bm.handle, bm.w, bm.bpp);
    undo_clear(u);
    return 1;
}
