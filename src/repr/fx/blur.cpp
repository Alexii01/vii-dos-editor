#include <string.h>
#include "progress.h"
#include "blur.h"

Effect fx_blur = { "Blur", 0, FX_BLUR };

#define ROWBYTES ((BLUR_K + 2) * 3 + 2)

static unsigned char bufA[ROWBYTES], bufB[ROWBYTES], bufC[ROWBYTES];
static unsigned char outbuf[BLUR_K * 3 + 2];

/* Loads pixels cx-1 .. cx+n of row y into buf (bpp bytes each). The row number is clamped to the
   image, and so are the ends of the row (the edge pixel is repeated). Pixels inside the area come
   from the undo backup (the originals), the rest from the image, which is untouched there. */
static int load_row(Bitmap &bm, const Undo &u, int y, int cx, int n, unsigned char *buf)
{
    int bpp = bm.bpp, lo = cx - 1, hi = cx + n, xa, xb, pos, end, c, in_rows;
    unsigned handle;
    unsigned long off;

    if (y < 0) y = 0;
    if (y > bm.h - 1) y = bm.h - 1;
    in_rows = (y >= u.y && y < u.y + u.h);
    xa = (lo < 0) ? 0 : lo;
    xb = (hi > bm.w - 1) ? bm.w - 1 : hi;
    for (pos = xa; pos <= xb; pos = end + 1) {
        if (in_rows && pos >= u.x && pos < u.x + u.w) {
            end = (xb < u.x + u.w - 1) ? xb : u.x + u.w - 1;
            handle = u.handle;
            off = ((unsigned long)(y - u.y) * u.w + (pos - u.x)) * bpp;
        } else {
            end = xb;
            if (in_rows && pos < u.x && u.x - 1 < end) end = u.x - 1;
            handle = bm.handle;
            off = ((unsigned long)y * bm.w + pos) * bpp;
        }
        if (!store_read(handle, off, buf + (pos - lo) * bpp, (unsigned)(end - pos + 1) * bpp))
            return 0;
    }
    if (lo < 0)
        for (c = 0; c < bpp; c++) buf[c] = buf[bpp + c];
    if (hi > bm.w - 1)
        for (c = 0; c < bpp; c++) buf[(n + 1) * bpp + c] = buf[n * bpp + c];
    return 1;
}

int blur_run(Bitmap &bm, int x0, int y0, int x1, int y1, Undo &u, Progress *p)
{
    int rw = x1 - x0 + 1, rh = y1 - y0 + 1, chunks = (rw + BLUR_K - 1) / BLUR_K;
    int cx, n, y, b, bpp = bm.bpp;
    unsigned char *a, *c, *d, *t;
    unsigned long done = 0;

    undo_clear(u);
    b = bm_backup(bm, u, x0, y0, rw, rh, p);
    if (b < 0) return -1;
    if (b == 0) { image_error = "Not enough extended memory"; return -1; }

    if (p) p->begin("Blurring", (unsigned long)rh * chunks);
    for (cx = x0; cx <= x1; cx += BLUR_K) {
        n = x1 - cx + 1;
        if (n > BLUR_K) n = BLUR_K;
        a = bufA; c = bufB; d = bufC;
        if (!load_row(bm, u, y0 - 1, cx, n, a) || !load_row(bm, u, y0, cx, n, c) ||
            !load_row(bm, u, y0 + 1, cx, n, d))
            goto fail;
        for (y = y0; y <= y1; y++) {
            bm.blur_row(a, c, d, outbuf, n);
            if (!store_write(bm.handle, ((unsigned long)y * bm.w + cx) * bpp, outbuf, n * bpp))
                goto fail;
            t = a; a = c; c = d; d = t;                     /* the window moves down one row */
            if (y < y1 && !load_row(bm, u, y + 2, cx, n, d)) goto fail;
            done++;
            if (p && !p->step(done)) goto cancelled;
        }
    }
    if (p) p->end();
    return 1;

cancelled:
    store_restore_rect(u, bm.handle, bm.w, bm.bpp);
    undo_clear(u);
    if (p) p->end();
    image_error = "Cancelled";
    return -1;
fail:
    store_restore_rect(u, bm.handle, bm.w, bm.bpp);
    undo_clear(u);
    if (p) p->end();
    image_error = "Extended memory error";
    return -1;
}