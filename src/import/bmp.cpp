#include <stdio.h>
#include <string.h>
#include <alloc.h>
#include "le.h"
#include "store.h"
#include "indexed.h"
#include "progress.h"
#include "bmp.h"

#define MAX_DIM 32767           /* the most an int holds; the real limit is the free extended memory */

/* 8-bit uncompressed BMP -> Indexed */
Bitmap *import_bmp(const char *path, Progress *pg)
{
    FILE *f;
    unsigned char hdr[54], ent[4];
    unsigned char *rowbuf;
    long hsize, w, hraw, off, clr, comp;
    unsigned long rowbytes;
    int i, x, y, h, top_down, ok;
    Indexed *t;

    f = fopen(path, "rb");
    if (!f) { image_error = "Cannot open file"; return 0; }
    if (fread(hdr, 1, 54, f) != 54 || hdr[0] != 'B' || hdr[1] != 'M') {
        fclose(f); image_error = "Not a BMP file"; return 0;
    }
    off = rd32(hdr + 10);
    hsize = rd32(hdr + 14);
    w = rd32(hdr + 18);
    hraw = rd32(hdr + 22);
    comp = rd32(hdr + 30);
    clr = rd32(hdr + 46);
    if (hsize < 40 || rd16(hdr + 28) != 8 || comp != 0) {
        fclose(f); image_error = "Only 8-bit uncompressed BMP"; return 0;
    }
    top_down = hraw < 0;
    if (top_down) hraw = -hraw;
    if (w < 1 || hraw < 1 || w > MAX_DIM || hraw > MAX_DIM) {
        fclose(f); image_error = "Unsupported image size"; return 0;
    }
    h = (int)hraw;
    if (clr == 0) clr = 256;
    if (clr > 256) { fclose(f); image_error = "Bad palette"; return 0; }

    t = new Indexed;
    if (!t) { fclose(f); image_error = "Not enough memory"; return 0; }
    t->ncolors = (int)clr;
    fseek(f, 14L + hsize, SEEK_SET);
    for (i = 0; i < t->ncolors; i++) {
        if (fread(ent, 1, 4, f) != 4) {
            delete t; fclose(f); image_error = "Truncated file"; return 0;
        }
        t->pal[i][0] = ent[2]; t->pal[i][1] = ent[1]; t->pal[i][2] = ent[0];   /* BGRA -> RGB */
    }
    if (!t->alloc((int)w, h)) { delete t; fclose(f); return 0; }

    rowbytes = ((unsigned long)w + 3) & ~3UL;           /* rows are padded to 4 bytes */
    rowbuf = (unsigned char *)farmalloc(rowbytes + 2);
    if (!rowbuf) { delete t; fclose(f); image_error = "Not enough memory"; return 0; }

    fseek(f, off, SEEK_SET);
    ok = 1;
    if (pg) pg->begin("Loading image", (unsigned long)h);
    for (i = 0; i < h && ok; i++) {
        if (fread(rowbuf, 1, (size_t)rowbytes, f) < (size_t)t->w) {
            image_error = "Truncated file"; ok = 0; break;
        }
        if (t->ncolors < 256)
            for (x = 0; x < t->w; x++)
                if (rowbuf[x] >= t->ncolors) rowbuf[x] = 0;
        y = top_down ? i : h - 1 - i;                   /* BMP is usually stored bottom-up */
        if (!store_write(t->handle, (unsigned long)y * t->w, rowbuf, t->w)) {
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