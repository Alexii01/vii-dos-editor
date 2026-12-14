#include <stdio.h>
#include <string.h>
#include <alloc.h>
#include "le.h"
#include "pix.h"
#include "store.h"
#include "indexed.h"
#include "rgb.h"
#include "progress.h"
#include "bmp.h"

#define MAX_DIM 32767           /* the most an int holds; the real limit is the free extended memory */

/* uncompressed 8-bit BMP -> Indexed, uncompressed 24-bit BMP -> Rgb */
Bitmap *import_bmp(const char *path, Progress *pg)
{
    FILE *f;
    unsigned char hdr[54], ent[4];
    unsigned char *rowbuf;
    long hsize, w, hraw, off, clr, comp;
    unsigned long rowbytes;
    unsigned bits, rowpix;
    int i, x, y, h, bpp, top_down, ok;
    Indexed *ti = 0;
    Bitmap *t;

    f = fopen(path, "rb");
    if (!f) { image_error = "Cannot open file"; return 0; }
    if (fread(hdr, 1, 54, f) != 54 || hdr[0] != 'B' || hdr[1] != 'M') {
        fclose(f); image_error = "Not a BMP file"; return 0;
    }
    off = rd32(hdr + 10);
    hsize = rd32(hdr + 14);
    w = rd32(hdr + 18);
    hraw = rd32(hdr + 22);
    bits = rd16(hdr + 28);
    comp = rd32(hdr + 30);
    clr = rd32(hdr + 46);
    if (hsize < 40 || (bits != 8 && bits != 24) || comp != 0) {
        fclose(f); image_error = "Only 8-bit and 24-bit uncompressed BMP"; return 0;
    }
    top_down = hraw < 0;
    if (top_down) hraw = -hraw;
    if (w < 1 || hraw < 1 || w > MAX_DIM || hraw > MAX_DIM) {
        fclose(f); image_error = "Unsupported image size"; return 0;
    }
    if (bits == 24 && w > RGB_MAX_W) {
        fclose(f); image_error = "Image too wide (24-bit BMP)"; return 0;
    }
    h = (int)hraw;
    bpp = bits / 8;

    if (bits == 8) {
        if (clr == 0) clr = 256;
        if (clr > 256) { fclose(f); image_error = "Bad palette"; return 0; }
        ti = new Indexed;
        t = ti;
    } else {
        t = new Rgb;
    }
    if (!t) { fclose(f); image_error = "Not enough memory"; return 0; }

    if (ti) {
        ti->ncolors = (int)clr;
        fseek(f, 14L + hsize, SEEK_SET);
        for (i = 0; i < ti->ncolors; i++) {
            if (fread(ent, 1, 4, f) != 4) {
                delete t; fclose(f); image_error = "Truncated file"; return 0;
            }
            ti->pal[i][0] = ent[2]; ti->pal[i][1] = ent[1]; ti->pal[i][2] = ent[0];   /* BGRA -> RGB */
        }
    }
    if (!t->alloc((int)w, h)) { delete t; fclose(f); return 0; }

    rowpix = (unsigned)w * (unsigned)bpp;               /* bytes of pixels in one row */
    rowbytes = ((unsigned long)rowpix + 3) & ~3UL;      /* rows are padded to 4 bytes */
    rowbuf = (unsigned char *)farmalloc(rowbytes + 2);
    if (!rowbuf) { delete t; fclose(f); image_error = "Not enough memory"; return 0; }

    fseek(f, off, SEEK_SET);
    ok = 1;
    if (pg) pg->begin("Loading image", (unsigned long)h);
    for (i = 0; i < h && ok; i++) {
        if (fread(rowbuf, 1, (size_t)rowbytes, f) < (size_t)rowpix) {
            image_error = "Truncated file"; ok = 0; break;
        }
        if (ti) {
            if (ti->ncolors < 256)
                for (x = 0; x < ti->w; x++)
                    if (rowbuf[x] >= ti->ncolors) rowbuf[x] = 0;
        } else {
            pix_swap_rb(rowbuf, (unsigned)w);           /* BGR -> RGB */
        }
        y = top_down ? i : h - 1 - i;                   /* BMP is usually stored bottom-up */
        if (!store_write(t->handle, (unsigned long)y * rowpix, rowbuf, rowpix)) {
            image_error = "Extended memory error"; ok = 0; break;
        }
        if (pg && !pg->step((unsigned long)(i + 1))) { image_error = "Cancelled"; ok = 0; }
    }
    if (pg) pg->end();
    farfree(rowbuf);
    fclose(f);
    if (!ok) { delete t; return 0; }

    t->set_file(path);
    return t;
}