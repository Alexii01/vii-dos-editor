#include <string.h>
#include <alloc.h>
#include "xmem.h"
#include "store.h"

const char *image_error = "";

#define CHUNK 1024              /* bytes moved per XMS call when streaming */

static unsigned char chunk[CHUNK + 2];
static unsigned char chunk2[CHUNK + 2];
static unsigned char pad[2];
static unsigned char *tin = 0, *tout = 0;       /* rotation tiles, allocated on first use */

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
   The block is cut into 64x64 tiles: each tile is read row by row, turned in
   conventional memory and written as pieces of rows of the destination. */

int store_rotate_block(unsigned src, int sw, int sx, int sy, int bw, int bh,
                       unsigned dst, int dw, int dh, int dx, int dy, int bpp, int clockwise)
{
    unsigned char *p, *q;
    int tx, ty, r, i, k, c, tw, th, row, col, k0, k1, stride = STORE_TILE * bpp;
    unsigned long off;

    if (!tin) {
        tin  = (unsigned char *)farmalloc((unsigned long)STORE_TILE * STORE_TILE * 3 + 2);
        tout = (unsigned char *)farmalloc((unsigned long)STORE_TILE * STORE_TILE * 3 + 2);
        if (!tin || !tout) {
            if (tin) farfree(tin);
            if (tout) farfree(tout);
            tin = tout = 0;
            image_error = "Not enough memory";
            return 0;
        }
    }
    for (ty = 0; ty < bh; ty += STORE_TILE) {
        th = bh - ty;
        if (th > STORE_TILE) th = STORE_TILE;
        for (tx = 0; tx < bw; tx += STORE_TILE) {
            tw = bw - tx;
            if (tw > STORE_TILE) tw = STORE_TILE;
            for (r = 0; r < th; r++)
                if (!store_read(src, ((unsigned long)(sy + ty + r) * sw + sx + tx) * bpp,
                                tin + r * stride, tw * bpp))
                    return 0;
            for (i = 0; i < tw; i++) {              /* source column i becomes one piece of a row */
                q = tout + i * stride;
                for (k = 0; k < th; k++) {
                    p = tin + (clockwise ? th - 1 - k : k) * stride + i * bpp;
                    for (c = 0; c < bpp; c++) q[k * bpp + c] = p[c];
                }
                if (clockwise) { row = dy + tx + i;             col = dx + (bh - ty - th); }
                else           { row = dy + (bw - 1 - tx - i);  col = dx + ty; }
                if (row < 0 || row >= dh) continue;             /* clipped */
                k0 = (col < 0) ? -col : 0;
                k1 = (col + th > dw) ? dw - col : th;
                if (k0 >= k1) continue;
                off = ((unsigned long)row * dw + col + k0) * bpp;
                if (!store_write(dst, off, q + k0 * bpp, (k1 - k0) * bpp)) return 0;
            }
        }
    }
    return 1;
}

/* ---------- flips ---------- */

/* swaps the w pixels starting at x0 of rows ya and yb */
int store_swap_rows(unsigned handle, int iw, int bpp, int x0, int ya, int yb, int w)
{
    unsigned long total = (unsigned long)w * bpp, done, oa, ob;
    int c;
    oa = ((unsigned long)ya * iw + x0) * bpp;
    ob = ((unsigned long)yb * iw + x0) * bpp;
    for (done = 0; done < total; done += c) {
        c = (total - done > CHUNK) ? CHUNK : (int)(total - done);
        if (!store_read(handle, oa + done, chunk, c) || !store_read(handle, ob + done, chunk2, c))
            return 0;
        if (!store_write(handle, oa + done, chunk2, c) || !store_write(handle, ob + done, chunk, c))
            return 0;
    }
    return 1;
}

static void reverse_pixels(unsigned char *buf, int count, int bpp)
{
    int a = 0, b = count - 1, c;
    unsigned char t;
    while (a < b) {
        for (c = 0; c < bpp; c++) {
            t = buf[a * bpp + c];
            buf[a * bpp + c] = buf[b * bpp + c];
            buf[b * bpp + c] = t;
        }
        a++; b--;
    }
}

/* mirrors the w pixels starting at x0 of row y: pieces from both ends are swapped and reversed */
int store_reverse_row(unsigned handle, int iw, int bpp, int x0, int y, int w)
{
    int per = CHUNK / bpp, i = 0, c;
    unsigned long base = (unsigned long)y * iw + x0;
    while (i < w / 2) {
        c = w / 2 - i;
        if (c > per) c = per;
        if (!store_read(handle, (base + i) * bpp, chunk, c * bpp)) return 0;
        if (!store_read(handle, (base + w - i - c) * bpp, chunk2, c * bpp)) return 0;
        reverse_pixels(chunk, c, bpp);
        reverse_pixels(chunk2, c, bpp);
        if (!store_write(handle, (base + i) * bpp, chunk2, c * bpp)) return 0;
        if (!store_write(handle, (base + w - i - c) * bpp, chunk, c * bpp)) return 0;
        i += c;
    }
    return 1;
}

/* ---------- undo ---------- */

void undo_init(Undo &u)
{
    memset(&u, 0, sizeof(Undo));
}

void undo_clear(Undo &u)
{
    store_free(u.handle);
    if (u.map) farfree(u.map);
    undo_init(u);
}

void undo_set_rotation(Undo &u, int clockwise)
{
    undo_clear(u);
    u.valid = 1;
    u.rot = clockwise ? 1 : -1;
}

int store_backup_alloc(Undo &u, int x0, int y0, int w, int ht, int bpp)
{
    undo_clear(u);
    u.handle = store_alloc((unsigned long)w * ht * bpp);
    if (!u.handle) return 0;
    u.x = x0; u.y = y0; u.w = w; u.h = ht;
    return 1;
}

int store_backup_row(const Undo &u, unsigned src, int iw, int bpp, int row)
{
    return store_copy(u.handle, (unsigned long)row * u.w * bpp,
                      src, ((unsigned long)(u.y + row) * iw + u.x) * bpp, (unsigned long)u.w * bpp);
}

void store_restore_rect(const Undo &u, unsigned dst, int iw, int bpp)
{
    int y;
    for (y = 0; y < u.h; y++)
        store_copy(dst, ((unsigned long)(u.y + y) * iw + u.x) * bpp,
                   u.handle, (unsigned long)y * u.w * bpp, (unsigned long)u.w * bpp);
}

/* ---------- tile backup for strokes and fills ---------- */

#define TILE_UNDO_BUDGET 6000000UL      /* most bytes of saved tiles per stroke */

int store_tiles_begin(Undo &u, int iw, int ih, int bpp)
{
    unsigned long ntiles, slotbytes, slots;

    undo_clear(u);
    u.tcols = (iw + STORE_TILE - 1) / STORE_TILE;
    ntiles = (unsigned long)u.tcols * (unsigned long)((ih + STORE_TILE - 1) / STORE_TILE);
    if (ntiles > 30000UL) return 0;
    slotbytes = (unsigned long)STORE_TILE * STORE_TILE * bpp;
    slots = TILE_UNDO_BUDGET / slotbytes;
    if (slots > ntiles) slots = ntiles;
    if (slots < 1) slots = 1;
    while (slots >= 1) {                            /* shrink the budget until it fits */
        u.handle = store_alloc(slots * slotbytes);
        if (u.handle) break;
        slots /= 2;
    }
    if (!u.handle) return 0;
    u.map = (unsigned far *)farmalloc(ntiles * 2UL);
    if (!u.map) { store_free(u.handle); u.handle = 0; return 0; }
    memset(u.map, 0, (size_t)(ntiles * 2UL));
    u.tiled = 1;
    u.nslots = (unsigned)slots;
    u.used = 0;
    u.lost = 0;
    u.iw = iw; u.ih = ih; u.bpp = bpp;
    return 1;
}

/* saves the tiles that the rectangle x0,y0-x1,y1 touches, unless they are saved already */
void store_tiles_touch(Undo &u, unsigned src, int x0, int y0, int x1, int y1)
{
    int tx, ty, r, tw, th;
    unsigned idx;
    unsigned long slotbytes = (unsigned long)STORE_TILE * STORE_TILE * u.bpp;

    for (ty = y0 / STORE_TILE; ty <= y1 / STORE_TILE; ty++)
        for (tx = x0 / STORE_TILE; tx <= x1 / STORE_TILE; tx++) {
            idx = (unsigned)(ty * u.tcols + tx);
            if (u.map[idx]) continue;
            if (u.used >= u.nslots) { u.lost = 1; continue; }
            tw = u.iw - tx * STORE_TILE;
            if (tw > STORE_TILE) tw = STORE_TILE;
            th = u.ih - ty * STORE_TILE;
            if (th > STORE_TILE) th = STORE_TILE;
            for (r = 0; r < th; r++)
                if (!store_copy(u.handle,
                                (unsigned long)u.used * slotbytes + (unsigned long)r * STORE_TILE * u.bpp,
                                src, ((unsigned long)(ty * STORE_TILE + r) * u.iw + tx * STORE_TILE) * u.bpp,
                                (unsigned long)tw * u.bpp)) {
                    u.lost = 1;
                    return;
                }
            u.used++;
            u.map[idx] = u.used;                    /* slot number + 1 */
        }
}

void store_tiles_restore(const Undo &u, unsigned dst)
{
    int tx, ty, r, tw, th, rows = (u.ih + STORE_TILE - 1) / STORE_TILE;
    unsigned idx;
    unsigned long slotbytes = (unsigned long)STORE_TILE * STORE_TILE * u.bpp;

    for (ty = 0; ty < rows; ty++)
        for (tx = 0; tx < u.tcols; tx++) {
            idx = (unsigned)(ty * u.tcols + tx);
            if (!u.map[idx]) continue;
            tw = u.iw - tx * STORE_TILE;
            if (tw > STORE_TILE) tw = STORE_TILE;
            th = u.ih - ty * STORE_TILE;
            if (th > STORE_TILE) th = STORE_TILE;
            for (r = 0; r < th; r++)
                store_copy(dst, ((unsigned long)(ty * STORE_TILE + r) * u.iw + tx * STORE_TILE) * u.bpp,
                           u.handle,
                           (unsigned long)(u.map[idx] - 1) * slotbytes + (unsigned long)r * STORE_TILE * u.bpp,
                           (unsigned long)tw * u.bpp);
        }
}

int store_tiles_finish(Undo &u)
{
    if (u.used == 0 || u.lost) { undo_clear(u); return 0; }
    u.valid = 1;
    return 1;
}