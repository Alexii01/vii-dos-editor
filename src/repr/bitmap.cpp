#include <string.h>
#include <ctype.h>
#include <alloc.h>
#include "progress.h"
#include "blur.h"
#include "bitmap.h"

#define BIG_PIXELS  1000000UL           /* bigger areas get a progress bar */
#define RAWBUF_SIZE 21200u              /* (640-1)*11+1 source pixels of 3 bytes, plus slack */

static Progress *want(Progress *pg, int w, int h)
{
    return ((unsigned long)w * h > BIG_PIXELS) ? pg : 0;
}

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

/* ---------- undo backup ---------- */

int bm_backup(Bitmap &bm, Undo &u, int x0, int y0, int rw, int rh, Progress *p)
{
    int y;
    if (!store_backup_alloc(u, x0, y0, rw, rh, bm.bpp)) return 0;
    if (p) p->begin("Saving undo", (unsigned long)rh);
    for (y = 0; y < rh; y++) {
        if (!store_backup_row(u, bm.handle, bm.w, bm.bpp, y)) {
            undo_clear(u);
            if (p) p->end();
            return 0;
        }
        if (p && !p->step((unsigned long)(y + 1))) {
            undo_clear(u);
            p->end();
            image_error = "Cancelled";
            return -1;
        }
    }
    if (p) p->end();
    u.valid = 1;
    return 1;
}

static void put_back(Bitmap &bm, Undo &u, Progress *p, const char *why)
{
    store_restore_rect(u, bm.handle, bm.w, bm.bpp);
    undo_clear(u);
    if (p) p->end();
    image_error = why;
}

/* ---------- effects ---------- */

int Bitmap::apply(const Effect *fx, int param, int x0, int y0, int x1, int y1, Undo &u, Progress *pg)
{
    unsigned char table[256];
    int rw = x1 - x0 + 1, rh = y1 - y0 + 1, y, changed = 0, b;
    Progress *p = want(pg, rw, rh);

    if (fx->kind == FX_BLUR) return blur_run(*this, x0, y0, x1, y1, u, p);

    build_table(fx, param, table);

    /* does the table change anything at all? */
    if (p) p->begin("Checking", (unsigned long)rh);
    for (y = 0; y < rh && !changed; y++) {
        changed = store_rect_changes(handle, w, bpp, x0, y0 + y, rw, 1, table);
        if (p && !p->step((unsigned long)(y + 1))) { p->end(); image_error = "Cancelled"; return -1; }
    }
    if (p) p->end();
    if (!changed) return 0;                         /* the previous undo stays valid */

    undo_clear(u);
    b = bm_backup(*this, u, x0, y0, rw, rh, p);
    if (b < 0) return -1;

    if (p) p->begin("Applying effect", (unsigned long)rh);
    for (y = 0; y < rh; y++) {
        store_remap_rect(handle, w, bpp, x0, y0 + y, rw, 1, table);
        if (p && !p->step((unsigned long)(y + 1)) && u.valid) {     /* cancelled: put the old pixels back */
            put_back(*this, u, p, "Cancelled");
            return -1;
        }
    }
    if (p) p->end();
    return u.valid ? 1 : 2;
}

/* ---------- flips ---------- */

int Bitmap::flip(int vertical, int x0, int y0, int x1, int y1, Undo &u, Progress *pg)
{
    int rw = x1 - x0 + 1, rh = y1 - y0 + 1, i, steps, ok = 1, b;
    Progress *p = want(pg, rw, rh);

    if ((vertical && rh < 2) || (!vertical && rw < 2)) return 0;
    undo_clear(u);
    b = bm_backup(*this, u, x0, y0, rw, rh, p);
    if (b < 0) return -1;

    steps = vertical ? rh / 2 : rh;
    if (p) p->begin("Flipping", (unsigned long)steps);
    for (i = 0; i < steps && ok; i++) {
        if (vertical) ok = store_swap_rows(handle, w, bpp, x0, y0 + i, y1 - i, rw);
        else          ok = store_reverse_row(handle, w, bpp, x0, y0 + i, rw);
        if (ok && p && !p->step((unsigned long)(i + 1)) && u.valid) {
            put_back(*this, u, p, "Cancelled");
            return -1;
        }
    }
    if (!ok) {
        if (u.valid) store_restore_rect(u, handle, w, bpp);
        undo_clear(u);
        if (p) p->end();
        image_error = "Extended memory error";
        return -1;
    }
    if (p) p->end();
    return u.valid ? 1 : 2;
}

/* ---------- turning the pixels of an area ---------- */

int Bitmap::rotate_sel(int clockwise, int x0, int y0, int x1, int y1, Undo &u, Progress *pg,
                       int *nx0, int *ny0, int *nx1, int *ny1)
{
    int bw = x1 - x0 + 1, bh = y1 - y0 + 1;
    int rx = x0 + (bw - bh) / 2, ry = y0 + (bh - bw) / 2;       /* turned block: bh wide, bw high */
    int ux0 = (x0 < rx) ? x0 : rx, uy0 = (y0 < ry) ? y0 : ry;   /* everything that may change */
    int ux1 = (x1 > rx + bh - 1) ? x1 : rx + bh - 1, uy1 = (y1 > ry + bw - 1) ? y1 : ry + bw - 1;
    int ty, th, b, ok = 1;
    Progress *p;

    if (ux0 < 0) ux0 = 0;
    if (uy0 < 0) uy0 = 0;
    if (ux1 > w - 1) ux1 = w - 1;
    if (uy1 > h - 1) uy1 = h - 1;
    p = want(pg, ux1 - ux0 + 1, uy1 - uy0 + 1);

    undo_clear(u);
    b = bm_backup(*this, u, ux0, uy0, ux1 - ux0 + 1, uy1 - uy0 + 1, p);
    if (b < 0) return -1;
    if (b == 0) { image_error = "Not enough extended memory"; return -1; }   /* the source lives in the backup */

    if (p) p->begin("Turning pixels", (unsigned long)((bh + STORE_TILE - 1) / STORE_TILE));
    for (ty = 0; ty < bh && ok; ty += STORE_TILE) {
        th = bh - ty;
        if (th > STORE_TILE) th = STORE_TILE;
        ok = store_rotate_block(u.handle, u.w, x0 - ux0, y0 - uy0 + ty, bw, th,
                                handle, w, h,
                                clockwise ? rx + (bh - ty - th) : rx + ty, ry,
                                bpp, clockwise);
        if (ok && p && !p->step((unsigned long)(ty / STORE_TILE + 1))) {
            put_back(*this, u, p, "Cancelled");
            return -1;
        }
    }
    if (!ok) {
        put_back(*this, u, p, "Extended memory error");
        return -1;
    }
    if (p) p->end();

    *nx0 = (rx < 0) ? 0 : rx;
    *ny0 = (ry < 0) ? 0 : ry;
    *nx1 = (rx + bh - 1 > w - 1) ? w - 1 : rx + bh - 1;
    *ny1 = (ry + bw - 1 > h - 1) ? h - 1 : ry + bw - 1;
    return 1;
}

/* ---------- turning the whole image ---------- */

int Bitmap::rotate(int clockwise, Progress *pg)
{
    unsigned nh;
    int ty, th, t;
    Progress *p = want(pg, w, h);

    nh = store_alloc((unsigned long)w * h * bpp);
    if (!nh) return 0;
    if (p) p->begin("Rotating", (unsigned long)h);
    for (ty = 0; ty < h; ty += STORE_TILE) {                /* the image is turned band by band */
        th = h - ty;
        if (th > STORE_TILE) th = STORE_TILE;
        if (!store_rotate_block(handle, w, 0, ty, w, th, nh, h, w,
                                clockwise ? h - ty - th : ty, 0, bpp, clockwise)) {
            store_free(nh);
            if (p) p->end();
            if (image_error[0] == 0) image_error = "Extended memory error";
            return 0;
        }
        if (p && !p->step((unsigned long)(ty + th))) {
            store_free(nh);
            p->end();
            image_error = "Cancelled";
            return 0;
        }
    }
    if (p) p->end();
    store_free(handle);
    handle = nh;
    t = w; w = h; h = t;
    return 1;
}

/* ---------- undo ---------- */

int undo_apply(Bitmap &bm, Undo &u, Progress *pg)
{
    if (!u.valid) return 0;
    if (u.tiled) {
        store_tiles_restore(u, bm.handle);
        undo_clear(u);
        return 1;
    }
    if (u.rot) {                                    /* last action was a rotation: turn back */
        if (!bm.rotate(u.rot < 0, pg)) return -1;
        undo_clear(u);
        return 1;
    }
    store_restore_rect(u, bm.handle, bm.w, bm.bpp);
    undo_clear(u);
    return 1;
}