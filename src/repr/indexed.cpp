#include <stdio.h>
#include <string.h>
#include <alloc.h>
#include "le.h"
#include "pix.h"
#include "progress.h"
#include "indexed.h"

Indexed::Indexed() : Bitmap(1)
{
    ncolors = 0;
    memset(pal, 0, sizeof(pal));
    ncache = 0;
    nvalid = 0;
}

Indexed::~Indexed()
{
    if (ncache) farfree(ncache);
}

int Indexed::create(int w_, int h_)
{
    int i;
    if (!alloc(w_, h_)) return 0;
    ncolors = 240;                      /* grey ramp */
    for (i = 0; i < 240; i++)
        pal[i][0] = pal[i][1] = pal[i][2] = (unsigned char)((long)i * 255 / 239);
    if (!store_fill(handle, 0UL, 239, (unsigned long)w * h)) {      /* white */
        image_error = "Extended memory error";
        return 0;
    }
    return 1;
}

const char *Indexed::ext() { return ".BMP"; }

/* the screen is a 16-bit mode: palette entries are converted to RGB565 once */
void Indexed::prepare_display()
{
    unsigned lut[256];
    int i;
    for (i = 0; i < 256; i++)
        lut[i] = (i < ncolors) ? rgb565(pal[i][0], pal[i][1], pal[i][2]) : 0;
    pix_set_palette(lut);
}

int Indexed::read_row(int x, int y, int n, int step, unsigned far *dst)
{
    unsigned char far *raw = bm_rawbuf();
    if (!raw) return 0;
    if (!store_read(handle, (unsigned long)y * w + x, raw, (unsigned)((n - 1) * step + 1)))
        return 0;
    pix_pal565(raw, dst, n, step);
    return 1;
}

/* palette indices expanded to R,G,B */
int Indexed::get_rgb(int x, int y, int n, unsigned char far *dst)
{
    unsigned char far *raw = bm_rawbuf();
    int i;
    if (!raw) return 0;
    if (!store_read(handle, (unsigned long)y * w + x, raw, n)) return 0;
    for (i = 0; i < n; i++) {
        dst[0] = pal[raw[i]][0];
        dst[1] = pal[raw[i]][1];
        dst[2] = pal[raw[i]][2];
        dst += 3;
    }
    return 1;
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
void Indexed::build_table(const Effect *fx, int param, unsigned char far *table)
{
    unsigned char lut[256];
    int i;
    fx->build(param, lut);
    for (i = 0; i < 256; i++) table[i] = (unsigned char)i;
    for (i = 0; i < ncolors; i++)
        table[i] = (unsigned char)nearest(lut[pal[i][0]], lut[pal[i][1]], lut[pal[i][2]], i);
}

/* the average colour of the 3x3 neighbourhood, mapped to the nearest palette entry.
   Averages are rounded to 5 bits per channel and the answers are cached. */
void Indexed::blur_row(const unsigned char far *a, const unsigned char far *c,
                       const unsigned char far *b, unsigned char far *out, int n)
{
    const unsigned char far *row[3];
    int i, r, k, sr, sg, sb, key;
    unsigned char p;

    if (!ncache) {
        ncache = (unsigned char far *)farmalloc(32768UL + 4096UL);
        if (ncache) {
            nvalid = ncache + 32768U;
            memset(nvalid, 0, 4096);
        }
    }
    if (!ncache) {                                  /* no memory: leave the pixels alone */
        for (i = 0; i < n; i++) out[i] = c[i + 1];
        return;
    }
    row[0] = a; row[1] = c; row[2] = b;
    for (i = 0; i < n; i++) {
        sr = sg = sb = 0;
        for (r = 0; r < 3; r++)
            for (k = 0; k < 3; k++) {
                p = row[r][i + k];
                sr += pal[p][0]; sg += pal[p][1]; sb += pal[p][2];
            }
        sr = (sr + 4) / 9; sg = (sg + 4) / 9; sb = (sb + 4) / 9;
        key = ((sr >> 3) << 10) | ((sg >> 3) << 5) | (sb >> 3);
        if (!(nvalid[key >> 3] & (1 << (key & 7)))) {
            ncache[key] = (unsigned char)nearest((sr & 0xF8) | 4, (sg & 0xF8) | 4, (sb & 0xF8) | 4, 0);
            nvalid[key >> 3] |= (unsigned char)(1 << (key & 7));
        }
        out[i] = ncache[key];
    }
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

void Indexed::color_bytes(int r, int g, int b, unsigned char far *out)
{
    out[0] = (unsigned char)nearest(r, g, b, 0);
}

void Indexed::color_rgb(const unsigned char far *px, int *r, int *g, int *b)
{
    *r = pal[px[0]][0]; *g = pal[px[0]][1]; *b = pal[px[0]][2];
}

int Indexed::palette_count() { return ncolors; }

const unsigned char far *Indexed::palette_rgb() { return &pal[0][0]; }