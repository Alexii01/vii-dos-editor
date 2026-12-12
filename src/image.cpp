#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <alloc.h>
#include "xmem.h"
#include "image.h"

const char *image_error = "";

#define MAX_DIM 32767       /* the most an int holds; the real limit is the free extended memory */
#define CHUNK   1024        /* bytes moved per XMS call when streaming through cbuf */
#define TILE    64          /* tile size used for rotation */

static unsigned char cbuf[CHUNK + 2];       /* staging buffer in conventional memory */
static unsigned char pad[2], pad2[2];
static unsigned char tile_in[TILE][TILE];
static unsigned char tile_out[TILE][TILE];

static unsigned rd16(const unsigned char *p) { return p[0] | ((unsigned)p[1] << 8); }
static long rd32(const unsigned char *p) { return (long)rd16(p) | ((long)rd16(p + 2) << 16); }
static void wr16(unsigned char *p, unsigned v) { p[0] = v & 0xFF; p[1] = v >> 8; }
static void wr32(unsigned char *p, long v)
{
    wr16(p, (unsigned)(v & 0xFFFFL));
    wr16(p + 2, (unsigned)(v >> 16));
}

/* ---------- extended-memory layer ---------- */

/* +2 bytes of slack: reads of odd length fetch one spare byte */
static unsigned px_alloc(unsigned long bytes)
{
    unsigned long kb = (bytes + 2UL + 1023UL) / 1024UL;
    unsigned handle;
    if (kb > 65535UL) { image_error = "Image too large (one XMS block is at most 64 MB)"; return 0; }
    handle = xms_alloc((unsigned)kb);
    if (!handle) image_error = "Not enough extended memory";
    return handle;
}

/* dst needs room for n rounded up to even */
static int xread(unsigned h, unsigned long off, unsigned char far *dst, unsigned n)
{
    if (n == 0) return 1;
    return xms_move((unsigned long)((n + 1) & ~1u), h, off, 0, (unsigned long)(void far *)dst);
}

/* an odd last byte is written through a read-modify-write of one word */
static int xwrite(unsigned h, unsigned long off, const unsigned char far *src, unsigned n)
{
    unsigned even = n & ~1u;
    if (even && !xms_move((unsigned long)even, 0, (unsigned long)(void far *)src, h, off))
        return 0;
    if (n & 1) {
        if (!xms_move(2UL, h, off + even, 0, (unsigned long)(void far *)pad)) return 0;
        pad[0] = src[even];
        if (!xms_move(2UL, 0, (unsigned long)(void far *)pad, h, off + even)) return 0;
    }
    return 1;
}

static int xfill(unsigned h, unsigned long off, unsigned char value, unsigned long n)
{
    unsigned c;
    memset(cbuf, value, CHUNK);
    while (n) {
        c = (n > CHUNK) ? CHUNK : (unsigned)n;
        if (!xwrite(h, off, cbuf, c)) return 0;
        off += c; n -= c;
    }
    return 1;
}

/* copies between two XMS blocks through cbuf (handles odd lengths and offsets) */
static int xcopy(unsigned dh, unsigned long doff, unsigned sh, unsigned long soff, unsigned long n)
{
    unsigned c;
    while (n) {
        c = (n > CHUNK) ? CHUNK : (unsigned)n;
        if (!xread(sh, soff, cbuf, c) || !xwrite(dh, doff, cbuf, c)) return 0;
        soff += c; doff += c; n -= c;
    }
    return 1;
}

int image_read(const Image &im, int x, int y, int n, unsigned char far *dst)
{
    return xread(im.handle, (unsigned long)y * im.w + x, dst, n);
}

/* ---------- image life cycle ---------- */

void image_init(Image &im)
{
    memset(&im, 0, sizeof(Image));
    strcpy(im.name, "NEW");
    im.is_new = 1;
}

void image_free(Image &im)
{
    if (im.handle) xms_free(im.handle);
    im.handle = 0;
}

static void set_name(Image &im, const char *path)
{
    const char *p = path, *q;
    int n = 0;
    for (q = path; *q; q++)
        if (*q == '\\' || *q == '/' || *q == ':') p = q + 1;
    while (*p && *p != '.' && n < 8) { im.name[n++] = (char)toupper(*p); p++; }
    im.name[n] = 0;
    if (n == 0) strcpy(im.name, "NEW");
}

int image_new(Image &im, int w, int h)
{
    Image t;
    int i;
    unsigned long bytes = (unsigned long)w * h;
    image_init(t);
    t.handle = px_alloc(bytes);
    if (!t.handle) return 0;
    t.w = w; t.h = h;
    t.ncolors = 240;                    /* grey ramp; the remaining slots are for the UI */
    for (i = 0; i < 240; i++)
        t.pal[i][0] = t.pal[i][1] = t.pal[i][2] = (unsigned char)((long)i * 255 / 239);
    if (!xfill(t.handle, 0UL, 239, bytes)) {            /* white */
        image_free(t);
        image_error = "Extended memory error";
        return 0;
    }
    image_free(im);
    im = t;
    return 1;
}

int image_load_bmp(Image &im, const char *path)
{
    FILE *f;
    unsigned char hdr[54], ent[4];
    unsigned char *rowbuf;
    long hsize, w, hraw, off, clr, comp;
    unsigned long rowbytes;
    int i, x, y, h, top_down, ok;
    Image t;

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

    image_init(t);
    t.w = (int)w; t.h = h; t.ncolors = (int)clr;
    fseek(f, 14L + hsize, SEEK_SET);
    for (i = 0; i < t.ncolors; i++) {
        if (fread(ent, 1, 4, f) != 4) { fclose(f); image_error = "Truncated file"; return 0; }
        t.pal[i][0] = ent[2]; t.pal[i][1] = ent[1]; t.pal[i][2] = ent[0];   /* BGRA -> RGB */
    }

    t.handle = px_alloc((unsigned long)t.w * t.h);
    if (!t.handle) { fclose(f); return 0; }             /* px_alloc set the message */
    rowbytes = ((unsigned long)w + 3) & ~3UL;           /* rows are padded to 4 bytes */
    rowbuf = (unsigned char *)farmalloc(rowbytes + 2);
    if (!rowbuf) {
        image_free(t); fclose(f);
        image_error = "Not enough memory"; return 0;
    }

    fseek(f, off, SEEK_SET);
    ok = 1;
    for (i = 0; i < h; i++) {
        if (fread(rowbuf, 1, (size_t)rowbytes, f) < (size_t)t.w) {
            image_error = "Truncated file"; ok = 0; break;
        }
        if (t.ncolors < 256)
            for (x = 0; x < t.w; x++)
                if (rowbuf[x] >= t.ncolors) rowbuf[x] = 0;
        y = top_down ? i : h - 1 - i;                   /* BMP is usually stored bottom-up */
        if (!xwrite(t.handle, (unsigned long)y * t.w, rowbuf, t.w)) {
            image_error = "Extended memory error"; ok = 0; break;
        }
    }
    farfree(rowbuf);
    fclose(f);
    if (!ok) { image_free(t); return 0; }

    set_name(t, path);
    t.is_new = 0;
    image_free(im);
    im = t;
    return 1;
}

int image_save_bmp(const Image &im, const char *path)
{
    FILE *f;
    unsigned char hdr[54], ent[4];
    unsigned char *rowbuf;
    unsigned long rowbytes, imgsize;
    int i, x, y, ok = 1;

    rowbytes = ((unsigned long)im.w + 3) & ~3UL;
    imgsize = rowbytes * im.h;
    rowbuf = (unsigned char *)farmalloc(rowbytes + 2);
    if (!rowbuf) { image_error = "Not enough memory"; return 0; }
    f = fopen(path, "wb");
    if (!f) { farfree(rowbuf); image_error = "Cannot create file"; return 0; }

    memset(hdr, 0, 54);
    hdr[0] = 'B'; hdr[1] = 'M';
    wr32(hdr + 2, 54L + 1024L + (long)imgsize);
    wr32(hdr + 10, 54L + 1024L);
    wr32(hdr + 14, 40L);
    wr32(hdr + 18, (long)im.w);
    wr32(hdr + 22, (long)im.h);
    wr16(hdr + 26, 1);
    wr16(hdr + 28, 8);
    wr32(hdr + 34, (long)imgsize);
    wr32(hdr + 38, 2835L);
    wr32(hdr + 42, 2835L);
    wr32(hdr + 46, 256L);
    if (fwrite(hdr, 1, 54, f) != 54) ok = 0;
    for (i = 0; i < 256 && ok; i++) {
        ent[0] = im.pal[i][2]; ent[1] = im.pal[i][1]; ent[2] = im.pal[i][0]; ent[3] = 0;
        if (fwrite(ent, 1, 4, f) != 4) ok = 0;
    }
    for (y = im.h - 1; y >= 0 && ok; y--) {             /* bottom-up */
        if (!xread(im.handle, (unsigned long)y * im.w, rowbuf, im.w)) {
            image_error = "Extended memory error"; ok = 0; break;
        }
        for (x = im.w; x < (int)rowbytes; x++) rowbuf[x] = 0;       /* row padding */
        if (fwrite(rowbuf, 1, (size_t)rowbytes, f) != (size_t)rowbytes) ok = 0;
    }
    fclose(f);
    farfree(rowbuf);
    if (!ok && image_error[0] == 0) image_error = "Write error";
    return ok;
}

/* ---------- effects ----------
   Every effect only depends on a pixel's colour, so it is computed once per palette
   entry (remap[old index] = nearest palette index of the new colour) and then applied
   to the pixels with a table lookup. */

static long sq(int v) { return (long)v * v; }
static int clamp255(int v) { return v < 0 ? 0 : (v > 255 ? 255 : v); }

static int nearest_color(const Image &im, int r, int g, int b, int prefer)
{
    int i, best = prefer;
    long bd, d;
    bd = sq(im.pal[prefer][0] - r) + sq(im.pal[prefer][1] - g) + sq(im.pal[prefer][2] - b);
    for (i = 0; i < im.ncolors && bd > 0; i++) {
        d = sq(im.pal[i][0] - r) + sq(im.pal[i][1] - g) + sq(im.pal[i][2] - b);
        if (d < bd) { bd = d; best = i; }               /* ties keep the original index */
    }
    return best;
}

static void build_remap(const Image &im, int kind, int param, unsigned char *remap)
{
    int i, r, g, b;
    for (i = 0; i < 256; i++) remap[i] = (unsigned char)i;
    for (i = 0; i < im.ncolors; i++) {
        r = im.pal[i][0]; g = im.pal[i][1]; b = im.pal[i][2];
        if (kind == FX_BRIGHT) {
            r = clamp255(r + param); g = clamp255(g + param); b = clamp255(b + param);
        } else if (kind == FX_CONTRAST) {
            if (param > 0) {                            /* x 1.25 around mid-grey */
                r = clamp255((r - 128) * 5 / 4 + 128);
                g = clamp255((g - 128) * 5 / 4 + 128);
                b = clamp255((b - 128) * 5 / 4 + 128);
            } else {                                    /* x 0.8 */
                r = clamp255((r - 128) * 4 / 5 + 128);
                g = clamp255((g - 128) * 4 / 5 + 128);
                b = clamp255((b - 128) * 4 / 5 + 128);
            }
        } else {
            r = 255 - r; g = 255 - g; b = 255 - b;
        }
        remap[i] = (unsigned char)nearest_color(im, r, g, b, i);
    }
}

/* does the remap alter at least one pixel of the rectangle? */
static int rect_changes(const Image &im, int x0, int y0, int w, int h, const unsigned char *remap)
{
    int y, done, c, i;
    for (y = 0; y < h; y++)
        for (done = 0; done < w; done += c) {
            c = w - done;
            if (c > CHUNK) c = CHUNK;
            if (!xread(im.handle, (unsigned long)(y0 + y) * im.w + x0 + done, cbuf, c)) return 0;
            for (i = 0; i < c; i++)
                if (remap[cbuf[i]] != cbuf[i]) return 1;
        }
    return 0;
}

static void rect_remap(const Image &im, int x0, int y0, int w, int h, const unsigned char *remap)
{
    int y, done, c, i;
    unsigned long off;
    for (y = 0; y < h; y++)
        for (done = 0; done < w; done += c) {
            c = w - done;
            if (c > CHUNK) c = CHUNK;
            off = (unsigned long)(y0 + y) * im.w + x0 + done;
            if (!xread(im.handle, off, cbuf, c)) return;
            for (i = 0; i < c; i++) cbuf[i] = remap[cbuf[i]];
            xwrite(im.handle, off, cbuf, c);
        }
}

int image_effect(Image &im, Undo &u, int x0, int y0, int x1, int y1, int kind, int param)
{
    unsigned char remap[256];
    int y, w = x1 - x0 + 1, h = y1 - y0 + 1;

    build_remap(im, kind, param, remap);
    if (!rect_changes(im, x0, y0, w, h, remap)) return 0;   /* the previous undo stays valid */

    undo_clear(u);
    u.handle = px_alloc((unsigned long)w * h);
    if (u.handle) {
        u.valid = 1; u.x = x0; u.y = y0; u.w = w; u.h = h;
        for (y = 0; y < h; y++)
            if (!xcopy(u.handle, (unsigned long)y * w,
                       im.handle, (unsigned long)(y0 + y) * im.w + x0, (unsigned long)w)) {
                undo_clear(u);                              /* backup failed: apply without undo */
                break;
            }
    }
    rect_remap(im, x0, y0, w, h, remap);
    return u.valid ? 1 : 2;
}

/* ---------- rotation ----------
   The image is cut into 64x64 tiles: each tile is read row by row, turned in
   conventional memory and written back as rows of the new image. */

int image_rotate(Image &im, int clockwise)
{
    unsigned newh;
    int tx, ty, r, i, tw, th, nw = im.h, nh = im.w;

    newh = px_alloc((unsigned long)nw * nh);
    if (!newh) return 0;
    for (ty = 0; ty < im.h; ty += TILE) {
        th = im.h - ty;
        if (th > TILE) th = TILE;
        for (tx = 0; tx < im.w; tx += TILE) {
            tw = im.w - tx;
            if (tw > TILE) tw = TILE;
            for (r = 0; r < th; r++)
                if (!xread(im.handle, (unsigned long)(ty + r) * im.w + tx, tile_in[r], tw))
                    goto fail;
            for (i = 0; i < tw; i++) {
                if (clockwise) {                /* source column i becomes a row, bottom-up */
                    for (r = 0; r < th; r++) tile_out[i][r] = tile_in[th - 1 - r][i];
                    if (!xwrite(newh, (unsigned long)(tx + i) * nw + (im.h - ty - th), tile_out[i], th))
                        goto fail;
                } else {                        /* source column i becomes a row, from the right */
                    for (r = 0; r < th; r++) tile_out[i][r] = tile_in[r][i];
                    if (!xwrite(newh, (unsigned long)(im.w - 1 - tx - i) * nw + ty, tile_out[i], th))
                        goto fail;
                }
            }
        }
    }
    xms_free(im.handle);
    im.handle = newh;
    im.w = nw;
    im.h = nh;
    return 1;
fail:
    xms_free(newh);
    image_error = "Extended memory error";
    return 0;
}

/* ---------- undo ---------- */

void undo_init(Undo &u)
{
    u.valid = 0; u.handle = 0; u.rot = 0; u.x = u.y = u.w = u.h = 0;
}

void undo_clear(Undo &u)
{
    if (u.handle) xms_free(u.handle);
    undo_init(u);
}

void undo_set_rotation(Undo &u, int clockwise)
{
    undo_clear(u);
    u.valid = 1;
    u.rot = clockwise ? 1 : -1;
}

int undo_apply(Image &im, Undo &u)
{
    int y;
    if (!u.valid) return 0;
    if (u.rot) {                                    /* last action was a rotation: turn back */
        if (!image_rotate(im, u.rot < 0)) return -1;
        undo_clear(u);
        return 1;
    }
    for (y = 0; y < u.h; y++)
        xcopy(im.handle, (unsigned long)(u.y + y) * im.w + u.x,
              u.handle, (unsigned long)y * u.w, (unsigned long)u.w);
    undo_clear(u);
    return 1;
}