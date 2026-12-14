#include <stdio.h>
#include <ctype.h>
#include <alloc.h>
#include "store.h"
#include "rgb.h"
#include "progress.h"
#include "ppm.h"

/* next unsigned integer of a PPM header, skipping white space and # comments; -1 on error */
static long header_int(FILE *f)
{
    int c;
    long v = 0;
    do {
        c = fgetc(f);
        if (c == '#') {
            do c = fgetc(f); while (c != '\n' && c != EOF);
        }
    } while (c != EOF && isspace(c));
    if (c < '0' || c > '9') return -1;
    while (c >= '0' && c <= '9') {
        v = v * 10 + (c - '0');
        if (v > 100000L) return -1;
        c = fgetc(f);                   /* the character after the number is consumed */
    }
    if (c == '#') ungetc(c, f);
    return v;
}

/* binary PPM (P6), maxval 1..255 -> Rgb */
Bitmap *import_ppm(const char *path, Progress *pg)
{
    FILE *f;
    long w, h, maxval;
    unsigned char *rowbuf;
    unsigned char scale[256];
    unsigned rowpix, x;
    int i, ok, c1, c2;
    Rgb *t;

    f = fopen(path, "rb");
    if (!f) { image_error = "Cannot open file"; return 0; }
    c1 = fgetc(f);
    c2 = fgetc(f);
    if (c1 != 'P' || c2 != '6') {
        fclose(f); image_error = "Only binary PPM (P6)"; return 0;
    }
    w = header_int(f);
    h = header_int(f);
    maxval = header_int(f);
    if (w < 1 || h < 1 || maxval < 1) {
        fclose(f); image_error = "Bad PPM header"; return 0;
    }
    if (maxval > 255) {
        fclose(f); image_error = "Only 8-bit PPM (maxval up to 255)"; return 0;
    }
    if (w > RGB_MAX_W || h > 32767L) {
        fclose(f); image_error = "Unsupported image size"; return 0;
    }
    for (i = 0; i < 256; i++)           /* maxval < 255: stretch to the full range */
        scale[i] = (unsigned char)(i >= maxval ? 255 : (long)i * 255 / maxval);

    t = new Rgb;
    if (!t) { fclose(f); image_error = "Not enough memory"; return 0; }
    if (!t->alloc((int)w, (int)h)) { delete t; fclose(f); return 0; }

    rowpix = (unsigned)w * 3;
    rowbuf = (unsigned char *)farmalloc((unsigned long)rowpix + 2);
    if (!rowbuf) { delete t; fclose(f); image_error = "Not enough memory"; return 0; }

    ok = 1;
    if (pg) pg->begin("Loading image", (unsigned long)h);
    for (i = 0; i < (int)h && ok; i++) {
        if (fread(rowbuf, 1, rowpix, f) < rowpix) {
            image_error = "Truncated file"; ok = 0; break;
        }
        if (maxval != 255)
            for (x = 0; x < rowpix; x++) rowbuf[x] = scale[rowbuf[x]];
        if (!store_write(t->handle, (unsigned long)i * rowpix, rowbuf, rowpix)) {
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