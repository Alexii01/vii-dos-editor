#include <stdio.h>
#include <string.h>
#include <alloc.h>
#include "le.h"
#include "pix.h"
#include "progress.h"
#include "blur.h"
#include "rgb.h"

Rgb::Rgb() : Bitmap(3)
{
}

Rgb::~Rgb()
{
}

const char *Rgb::ext() { return ".BMP"; }

void Rgb::prepare_display()
{
    /* true colour needs no palette */
}

int Rgb::read_row(int x, int y, int n, int step, unsigned far *dst)
{
    unsigned char far *raw = bm_rawbuf();
    if (!raw) return 0;
    if (!store_read(handle, ((unsigned long)y * w + x) * 3,
                    raw, (unsigned)(((n - 1) * step + 1) * 3)))
        return 0;
    pix_rgb565(raw, dst, n, step * 3);
    return 1;
}

int Rgb::get_rgb(int x, int y, int n, unsigned char far *dst)
{
    return store_read(handle, ((unsigned long)y * w + x) * 3, dst, (unsigned)n * 3);
}

/* the effect's table is applied to every byte of every pixel: exact, no palette involved */
void Rgb::build_table(const Effect *fx, int param, unsigned char far *table)
{
    fx->build(param, table);
}

/* every channel is the average of its 3x3 neighbours: column sums first, then three of them */
void Rgb::blur_row(const unsigned char far *a, const unsigned char far *c,
                   const unsigned char far *b, unsigned char far *out, int n)
{
    static unsigned col[(BLUR_K + 2) * 3];
    int j, m = (n + 2) * 3;
    for (j = 0; j < m; j++) col[j] = a[j] + c[j] + b[j];
    m = n * 3;
    for (j = 0; j < m; j++) out[j] = (unsigned char)((col[j] + col[j + 3] + col[j + 6] + 4) / 9);
}

/* 24-bit uncompressed BMP, bottom-up, BGR */
int Rgb::save(const char *path, Progress *pg)
{
    FILE *f;
    unsigned char hdr[54];
    unsigned char *rowbuf;
    unsigned long rowbytes, imgsize;
    unsigned rowpix, q;
    int y, ok = 1;

    if (w > RGB_MAX_W) { image_error = "Image too wide to save as BMP"; return 0; }
    rowpix = (unsigned)w * 3;
    rowbytes = ((unsigned long)rowpix + 3) & ~3UL;
    imgsize = rowbytes * h;
    rowbuf = (unsigned char *)farmalloc(rowbytes + 2);
    if (!rowbuf) { image_error = "Not enough memory"; return 0; }
    f = fopen(path, "wb");
    if (!f) { farfree(rowbuf); image_error = "Cannot create file"; return 0; }

    memset(hdr, 0, 54);
    hdr[0] = 'B'; hdr[1] = 'M';
    wr32(hdr + 2, 54L + (long)imgsize);
    wr32(hdr + 10, 54L);
    wr32(hdr + 14, 40L);
    wr32(hdr + 18, (long)w);
    wr32(hdr + 22, (long)h);
    wr16(hdr + 26, 1);
    wr16(hdr + 28, 24);
    wr32(hdr + 34, (long)imgsize);
    wr32(hdr + 38, 2835L);
    wr32(hdr + 42, 2835L);
    if (fwrite(hdr, 1, 54, f) != 54) { ok = 0; image_error = "Write error"; }

    if (pg) pg->begin("Saving image", (unsigned long)h);
    for (y = h - 1; y >= 0 && ok; y--) {
        if (!store_read(handle, (unsigned long)y * rowpix, rowbuf, rowpix)) {
            image_error = "Extended memory error"; ok = 0; break;
        }
        pix_swap_rb(rowbuf, (unsigned)w);                   /* RGB -> BGR */
        for (q = rowpix; q < (unsigned)rowbytes; q++) rowbuf[q] = 0;   /* row padding */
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

void Rgb::color_bytes(int r, int g, int b, unsigned char far *out)
{
    out[0] = (unsigned char)r; out[1] = (unsigned char)g; out[2] = (unsigned char)b;
}

void Rgb::color_rgb(const unsigned char far *px, int *r, int *g, int *b)
{
    *r = px[0]; *g = px[1]; *b = px[2];
}