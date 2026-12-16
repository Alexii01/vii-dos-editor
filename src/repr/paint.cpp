#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <alloc.h>
#include "progress.h"
#include "bitmap.h"

#define SEED_CAP       4096             /* pending spans of the fill */
#define FILL_MAX_BYTES 48000u           /* widest row (in bytes) the fill can work on */

struct Seed { int x, y; };

/* ---------- strokes ---------- */

int Bitmap::stroke_begin(Undo &u)
{
    return store_tiles_begin(u, w, h, bpp);
}

int Bitmap::stroke_end(Undo &u)
{
    if (!u.tiled) return 0;
    return store_tiles_finish(u);
}

static unsigned char pat[511 * 3 + 4];  /* a row of the current colour, as long as the widest disc */
static unsigned char pat_px[4];
static int pat_bpp = 0;

static void make_pattern(int bpp, const unsigned char far *px)
{
    int i;
    if (pat_bpp == bpp && memcmp(pat_px, px, bpp) == 0) return;
    for (i = 0; i < 511 * bpp; i += bpp) memcpy(pat + i, px, bpp);
    memcpy(pat_px, px, bpp);
    pat_bpp = bpp;
}

static int hw[256];                     /* hw[dy] = half width of the disc row dy rows from its centre */
static int hw_r = -1;

static void make_halves(int r)
{
    int dy;
    if (hw_r == r) return;
    for (dy = 0; dy <= r; dy++)
        hw[dy] = (int)sqrt((double)((long)r * r - (long)dy * dy));
    hw_r = r;
}

int Bitmap::disc(Undo &u, int cx, int cy, int r, const unsigned char far *px,
                 int cx0, int cy0, int cx1, int cy1, int *bx0, int *by0, int *bx1, int *by1)
{
    int y, dy, half, sa, sb;
    int xa = cx - r, xb = cx + r, ya = cy - r, yb = cy + r;

    if (xa < cx0) xa = cx0;
    if (xb > cx1) xb = cx1;
    if (ya < cy0) ya = cy0;
    if (yb > cy1) yb = cy1;
    if (xa > xb || ya > yb) return 0;

    make_halves(r);
    make_pattern(bpp, px);
    if (u.tiled) store_tiles_touch(u, handle, xa, ya, xb, yb);
    for (y = ya; y <= yb; y++) {
        dy = y - cy;
        if (dy < 0) dy = -dy;
        half = hw[dy];
        sa = cx - half; if (sa < cx0) sa = cx0;
        sb = cx + half; if (sb > cx1) sb = cx1;
        if (sa > sb) continue;
        store_write(handle, ((unsigned long)y * w + sa) * bpp, pat, (unsigned)(sb - sa + 1) * bpp);
    }
    *bx0 = xa; *by0 = ya; *bx1 = xb; *by1 = yb;
    return 1;
}

int Bitmap::stroke_line(Undo &u, int x0, int y0, int x1, int y1, int r, const unsigned char far *px,
                        int cx0, int cy0, int cx1, int cy1, int *bx0, int *by0, int *bx1, int *by1)
{
    int dx = x1 - x0, dy = y1 - y0, n, step = r / 3, i, x, y, any = 0;
    int a, b, c, d;

    n = (abs(dx) > abs(dy)) ? abs(dx) : abs(dy);
    if (step < 1) step = 1;
    for (i = 0; ; i += step) {
        if (i > n) i = n;
        x = n ? x0 + (int)((long)dx * i / n) : x0;
        y = n ? y0 + (int)((long)dy * i / n) : y0;
        if (disc(u, x, y, r, px, cx0, cy0, cx1, cy1, &a, &b, &c, &d)) {
            if (!any) { *bx0 = a; *by0 = b; *bx1 = c; *by1 = d; any = 1; }
            else {
                if (a < *bx0) *bx0 = a;
                if (b < *by0) *by0 = b;
                if (c > *bx1) *bx1 = c;
                if (d > *by1) *by1 = d;
            }
        }
        if (i >= n) break;
    }
    return any;
}

/* ---------- flood fill ----------
   Scanline fill: take a seed, widen it to a span, paint the span, and push a seed for every run
   of matching pixels in the rows above and below. The painted colour never matches the seed
   colour (checked first), so a pixel is never painted twice. */

#define MATCH(buf, i) (bpp == 1 ? mtab[(buf)[(unsigned)(i)]] : \
    (abs((int)(buf)[(unsigned)(i) * 3u] - sr) <= tol && \
     abs((int)(buf)[(unsigned)(i) * 3u + 1] - sg) <= tol && \
     abs((int)(buf)[(unsigned)(i) * 3u + 2] - sb) <= tol))

int Bitmap::flood(Undo &u, int sx, int sy, const unsigned char far *newpx, int tol,
                  int cx0, int cy0, int cx1, int cy1, Progress *pg)
{
    int cw = cx1 - cx0 + 1, ch = cy1 - cy0 + 1;
    unsigned rowbytes = (unsigned)cw * (unsigned)bpp;
    unsigned char far *row = 0;
    unsigned char far *row2 = 0;
    unsigned char far *q;
    Seed far *stk = 0;
    unsigned char seedpx[4], mtab[256], t;
    int sp = 0, xl, xr, x, i, k, yy, yy2, dy, in_run, filled = 0, sr, sg, sb, nr, ng, nb, a, b, c;
    unsigned long popped = 0;
    Progress *p = (pg && (unsigned long)cw * ch > 1000000UL) ? pg : 0;

    if (sx < cx0 || sx > cx1 || sy < cy0 || sy > cy1) return 0;
    if (rowbytes > FILL_MAX_BYTES) { image_error = "Fill area too wide"; return -1; }

    if (!store_read(handle, ((unsigned long)sy * w + sx) * bpp, seedpx, bpp)) {
        image_error = "Extended memory error";
        return -1;
    }
    color_rgb(seedpx, &sr, &sg, &sb);
    color_rgb(newpx, &nr, &ng, &nb);
    if (abs(nr - sr) <= tol && abs(ng - sg) <= tol && abs(nb - sb) <= tol)
        return 0;                                   /* the new colour is the old one (within tol) */
    if (bpp == 1)
        for (i = 0; i < 256; i++) {
            t = (unsigned char)i;
            color_rgb(&t, &a, &b, &c);
            mtab[i] = (unsigned char)(abs(a - sr) <= tol && abs(b - sg) <= tol && abs(c - sb) <= tol);
        }

    row  = (unsigned char far *)farmalloc((unsigned long)rowbytes + 4);
    row2 = (unsigned char far *)farmalloc((unsigned long)rowbytes + 4);
    stk  = (Seed far *)farmalloc((unsigned long)SEED_CAP * sizeof(Seed));
    if (!row || !row2 || !stk) {
        if (row) farfree(row);
        if (row2) farfree(row2);
        if (stk) farfree(stk);
        image_error = "Not enough memory";
        return -1;
    }

    stroke_begin(u);                                /* if there is no memory, the fill just has no undo */
    stk[0].x = sx; stk[0].y = sy; sp = 1;
    if (p) p->begin("Filling", (unsigned long)ch);

    while (sp > 0) {
        sp--;
        x = stk[sp].x; yy = stk[sp].y;
        popped++;
        if (p && !p->step(popped < (unsigned long)ch ? popped : (unsigned long)ch) && u.tiled)
            goto cancelled;
        if (!store_read(handle, ((unsigned long)yy * w + cx0) * bpp, row, rowbytes)) goto fail;
        i = x - cx0;
        if (!MATCH(row, i)) continue;               /* painted in the meantime */
        xl = i;
        while (xl > 0 && MATCH(row, xl - 1)) xl--;
        xr = i;
        while (xr < cw - 1 && MATCH(row, xr + 1)) xr++;

        if (u.tiled) store_tiles_touch(u, handle, cx0 + xl, yy, cx0 + xr, yy);
        if (bpp == 1) memset(row + xl, newpx[0], xr - xl + 1);
        else
            for (k = xl; k <= xr; k++) {
                q = row + (unsigned)k * 3u;
                q[0] = newpx[0]; q[1] = newpx[1]; q[2] = newpx[2];
            }
        if (!store_write(handle, ((unsigned long)yy * w + cx0 + xl) * bpp,
                         row + (unsigned)xl * (unsigned)bpp, (unsigned)(xr - xl + 1) * (unsigned)bpp))
            goto fail;
        filled = 1;

        for (dy = -1; dy <= 1; dy += 2) {           /* seeds in the row above and the row below */
            yy2 = yy + dy;
            if (yy2 < cy0 || yy2 > cy1) continue;
            if (!store_read(handle, ((unsigned long)yy2 * w + cx0) * bpp, row2, rowbytes)) goto fail;
            in_run = 0;
            for (k = xl; k <= xr; k++) {
                if (MATCH(row2, k)) {
                    if (!in_run) {
                        if (sp >= SEED_CAP) { image_error = "Fill too complex"; goto fail; }
                        stk[sp].x = cx0 + k; stk[sp].y = yy2; sp++;
                        in_run = 1;
                    }
                } else {
                    in_run = 0;
                }
            }
        }
    }

    if (p) p->end();
    farfree(row); farfree(row2); farfree(stk);
    if (!filled) { undo_clear(u); return 0; }
    return stroke_end(u) ? 1 : 2;

cancelled:
    store_tiles_restore(u, handle);
    undo_clear(u);
    if (p) p->end();
    farfree(row); farfree(row2); farfree(stk);
    image_error = "Cancelled";
    return -1;

fail:
    if (image_error[0] == 0 || strcmp(image_error, "Fill too complex") != 0)
        image_error = "Extended memory error";
    if (u.tiled) {                                  /* put everything back */
        store_tiles_restore(u, handle);
        undo_clear(u);
        if (p) p->end();
        farfree(row); farfree(row2); farfree(stk);
        return -1;
    }
    if (p) p->end();
    farfree(row); farfree(row2); farfree(stk);
    return filled ? 2 : -1;                         /* no backup: what was painted stays */
}