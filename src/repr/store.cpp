#include <string.h>
#include <alloc.h>
#include "xmem.h"
#include "store.h"

const char *image_error = "";

#define CHUNK 1024              /* bytes moved per XMS call when streaming */
#define TILE  64                /* rotation works on TILE x TILE pixel tiles */

static unsigned char chunk[CHUNK + 2];
static unsigned char pad[2];

/* +2 bytes of slack: reads of odd length fetch one spare byte */
unsigned store_alloc(unsigned long bytes)
{
    unsigned long kb = (bytes + 2UL + 1023UL) / 1024UL;
    unsigned handle;
    if (kb > 65535UL) { image_error = "Image too large (one XMS block is at most 64 MB)"; return 0; }
    handle = xms_alloc((unsigned)kb);
    if (!handle) image_error = "Not enough extended memory";
    return handle;
}

void store_free(unsigned handle)
{
    if (handle) xms_free(handle);
}

int store_read(unsigned handle, unsigned long off, unsigned char far *dst, unsigned n)
{
    if (n == 0) return 1;
    return xms_move((unsigned long)((n + 1) & ~1u), handle, off, 0, (unsigned long)(void far *)dst);
}

/* an odd last byte is written through a read-modify-write of one word */
int store_write(unsigned handle, unsigned long off, const unsigned char far *src, unsigned n)
{
    unsigned even = n & ~1u;
    if (even && !xms_move((unsigned long)even, 0, (unsigned long)(void far *)src, handle, off))
        return 0;
    if (n & 1) {
        if (!xms_move(2UL, handle, off + even, 0, (unsigned long)(void far *)pad)) return 0;
        pad[0] = src[even];
        if (!xms_move(2UL, 0, (unsigned long)(void far *)pad, handle, off + even)) return 0;
    }
    return 1;
}

int store_fill(unsigned handle, unsigned long off, unsigned char value, unsigned long n)
{
    unsigned c;
    memset(chunk, value, CHUNK);
    while (n) {
        c = (n > CHUNK) ? CHUNK : (unsigned)n;
        if (!store_write(handle, off, chunk, c)) return 0;
        off += c; n -= c;
    }
    return 1;
}

int store_copy(unsigned dh, unsigned long doff, unsigned sh, unsigned long soff, unsigned long n)
{
    unsigned c;
    while (n) {
        c = (n > CHUNK) ? CHUNK : (unsigned)n;
        if (!store_read(sh, soff, chunk, c) || !store_write(dh, doff, chunk, c)) return 0;
        soff += c; doff += c; n -= c;
    }
    return 1;
}

/* ---------- rectangles ---------- */

int store_rect_changes(unsigned handle, int iw, int bpp, int x0, int y0, int w, int ht,
                       const unsigned char far *table)
{
    int y, c, i;
    unsigned long done, rowbytes = (unsigned long)w * bpp, base;
    for (y = 0; y < ht; y++) {
        base = ((unsigned long)(y0 + y) * iw + x0) * bpp;
        for (done = 0; done < rowbytes; done += c) {
            c = (rowbytes - done > CHUNK) ? CHUNK : (int)(rowbytes - done);
            if (!store_read(handle, base + done, chunk, c)) return 0;
            for (i = 0; i < c; i++)
                if (table[chunk[i]] != chunk[i]) return 1;
        }
    }
    return 0;
}

void store_remap_rect(unsigned handle, int iw, int bpp, int x0, int y0, int w, int ht,
                      const unsigned char far *table)
{
    int y, c, i;
    unsigned long done, rowbytes = (unsigned long)w * bpp, base;
    for (y = 0; y < ht; y++) {
        base = ((unsigned long)(y0 + y) * iw + x0) * bpp;
        for (done = 0; done < rowbytes; done += c) {
            c = (rowbytes - done > CHUNK) ? CHUNK : (int)(rowbytes - done);
            if (!store_read(handle, base + done, chunk, c)) return;
            for (i = 0; i < c; i++) chunk[i] = table[chunk[i]];
            store_write(handle, base + done, chunk, c);
        }
    }
}

/* ---------- rotation ----------
   The image is cut into 64x64 tiles: each tile is read row by row, turned in
   conventional memory and written back as rows of the new image. */

unsigned store_rotate(unsigned src, int w, int ht, int bpp, int clockwise)
{
    unsigned dst;
    unsigned char *tin, *tout, *p, *q;
    int tx, ty, r, i, k, c, tw, th, nw = ht, stride = TILE * bpp;
    unsigned long off;

    dst = store_alloc((unsigned long)w * ht * bpp);
    if (!dst) return 0;
    tin  = (unsigned char *)farmalloc((unsigned long)stride * TILE + 2);
    tout = (unsigned char *)farmalloc((unsigned long)stride * TILE + 2);
    if (!tin || !tout) {
        if (tin) farfree(tin);
        if (tout) farfree(tout);
        store_free(dst);
        image_error = "Not enough memory";
        return 0;
    }
    for (ty = 0; ty < ht; ty += TILE) {
        th = ht - ty;
        if (th > TILE) th = TILE;
        for (tx = 0; tx < w; tx += TILE) {
            tw = w - tx;
            if (tw > TILE) tw = TILE;
            for (r = 0; r < th; r++)
                if (!store_read(src, ((unsigned long)(ty + r) * w + tx) * bpp,
                                tin + r * stride, tw * bpp))
                    goto fail;
            for (i = 0; i < tw; i++) {              /* source column i becomes one row */
                q = tout + i * stride;
                for (k = 0; k < th; k++) {
                    p = tin + (clockwise ? th - 1 - k : k) * stride + i * bpp;
                    for (c = 0; c < bpp; c++) q[k * bpp + c] = p[c];
                }
                if (clockwise) off = (unsigned long)(tx + i) * nw + (ht - ty - th);
                else           off = (unsigned long)(w - 1 - tx - i) * nw + ty;
                if (!store_write(dst, off * bpp, q, th * bpp)) goto fail;
            }
        }
    }
    farfree(tin);
    farfree(tout);
    return dst;
fail:
    farfree(tin);
    farfree(tout);
    store_free(dst);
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
    store_free(u.handle);
    undo_init(u);
}

void undo_set_rotation(Undo &u, int clockwise)
{
    undo_clear(u);
    u.valid = 1;
    u.rot = clockwise ? 1 : -1;
}

int store_backup_rect(Undo &u, unsigned src, int iw, int bpp, int x0, int y0, int w, int ht)
{
    int y;
    undo_clear(u);
    u.handle = store_alloc((unsigned long)w * ht * bpp);
    if (!u.handle) return 0;
    for (y = 0; y < ht; y++)
        if (!store_copy(u.handle, (unsigned long)y * w * bpp,
                        src, ((unsigned long)(y0 + y) * iw + x0) * bpp, (unsigned long)w * bpp)) {
            undo_clear(u);
            return 0;
        }
    u.valid = 1; u.x = x0; u.y = y0; u.w = w; u.h = ht;
    return 1;
}

void store_restore_rect(const Undo &u, unsigned dst, int iw, int bpp)
{
    int y;
    for (y = 0; y < u.h; y++)
        store_copy(dst, ((unsigned long)(u.y + y) * iw + u.x) * bpp,
                   u.handle, (unsigned long)y * u.w * bpp, (unsigned long)u.w * bpp);
}