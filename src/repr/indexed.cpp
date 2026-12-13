#include <stdio.h>
#include <string.h>
#include <alloc.h>
#include "le.h"
#include "gfx.h"
#include "progress.h"
#include "indexed.h"

Indexed::Indexed() : Bitmap(1)
{
    ncolors = 0;
    memset(pal, 0, sizeof(pal));
}

Indexed::~Indexed()
{
}

int Indexed::create(int w_, int h_)
{
    int i;
    if (!alloc(w_, h_)) return 0;
    ncolors = 240;                      /* grey ramp; the remaining slots are for the UI */
    for (i = 0; i < 240; i++)
        pal[i][0] = pal[i][1] = pal[i][2] = (unsigned char)((long)i * 255 / 239);
    if (!store_fill(handle, 0UL, 239, (unsigned long)w * h)) {      /* white */
        image_error = "Extended memory error";
        return 0;
    }
    return 1;
}

const char *Indexed::ext() { return ".BMP"; }

void Indexed::prepare_display()
{
    gfx_load_palette(pal, ncolors);
}

/* the screen is an 8-bit palette mode, so a pixel on screen is the index itself */
int Indexed::read_row(int x, int y, int n, unsigned char far *dst)
{
    return store_read(handle, (unsigned long)y * w + x, dst, n);
}

static long sq(int v) { return (long)v * v; }

int Indexed::nearest(int r, int g, int b, int prefer)
{
    int i, best = prefer;
    long bd, d;
    bd = sq(pal[prefer][0] - r) + sq(pal[prefer][1] - g) + sq(pal[prefer][2] - b);
    for (i = 0; i < ncolors && bd > 0; i++) {
        d = sq(pal[i][0] - r) + sq(pal[i][1] - g) + sq(pal[i][2] - b);
        if (d < bd) { bd = d; best = i; }               /* ties keep the original index */
    }
    return best;
}

/* the effect's table is applied to the palette; every index then maps to the
   palette entry nearest to the new colour */
int Indexed::apply(const Effect *fx, int param, int x0, int y0, int x1, int y1, Undo &u)
{
    unsigned char lut[256], remap[256];
    int i;
    fx->build(param, lut);
    for (i = 0; i < 256; i++) remap[i] = (unsigned char)i;
    for (i = 0; i < ncolors; i++)
        remap[i] = (unsigned char)nearest(lut[pal[i][0]], lut[pal[i][1]], lut[pal[i][2]], i);
    return apply_table(remap, x0, y0, x1, y1, u);
}

/* 8-bit uncompressed BMP, bottom-up */
int Indexed::save(const char *path, Progress *pg)
{
    FILE *f;
    unsigned char hdr[54], ent[4];
    unsigned char *rowbuf;
    unsigned long rowbytes, imgsize;
    int i, x, y, ok = 1;

    rowbytes = ((unsigned long)w + 3) & ~3UL;
    imgsize = rowbytes * h;
    rowbuf = (unsigned char *)farmalloc(rowbytes + 2);
    if (!rowbuf) { image_error = "Not enough memory"; return 0; }
    f = fopen(path, "wb");
    if (!f) { farfree(rowbuf); image_error = "Cannot create file"; return 0; }

    memset(hdr, 0, 54);
    hdr[0] = 'B'; hdr[1] = 'M';
    wr32(hdr + 2, 54L + 1024L + (long)imgsize);
    wr32(hdr + 10, 54L + 1024L);
    wr32(hdr + 14, 40L);
    wr32(hdr + 18, (long)w);
    wr32(hdr + 22, (long)h);
    wr16(hdr + 26, 1);
    wr16(hdr + 28, 8);
    wr32(hdr + 34, (long)imgsize);
    wr32(hdr + 38, 2835L);
    wr32(hdr + 42, 2835L);
    wr32(hdr + 46, 256L);
    if (fwrite(hdr, 1, 54, f) != 54) { ok = 0; image_error = "Write error"; }
    for (i = 0; i < 256 && ok; i++) {
        ent[0] = pal[i][2]; ent[1] = pal[i][1]; ent[2] = pal[i][0]; ent[3] = 0;
        if (fwrite(ent, 1, 4, f) != 4) { ok = 0; image_error = "Write error"; }
    }
    if (pg) pg->begin("Saving image", (unsigned long)h);
    for (y = h - 1; y >= 0 && ok; y--) {
        if (!store_read(handle, (unsigned long)y * w, rowbuf, w)) {
            image_error = "Extended memory error"; ok = 0; break;
        }
        for (x = w; x < (int)rowbytes; x++) rowbuf[x] = 0;          /* row padding */
        if (fwrite(rowbuf, 1, (size_t)rowbytes, f) != (size_t)rowbytes) {
            image_error = "Write error"; ok = 0; break;
        }
        if (pg && !pg->step((unsigned long)(h - y))) { image_error = "Cancelled"; ok = 0; }
    }
    if (pg) pg->end();
    fclose(f);
    farfree(rowbuf);
    if (!ok) remove(path);
    return ok;
}