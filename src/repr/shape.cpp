#include <math.h>
#include <string.h>
#include <alloc.h>
#include "progress.h"
#include "bitmap.h"

#define PI         3.14159265358979323846
#define ELL_N      160                  /* an ellipse is a polygon with this many corners */
#define STAR_INNER 0.4                  /* inner radius of a star, relative to the outer one */

struct Cap {                            /* one outline segment: a thick line with round ends */
    double px, py, qx, qy, r, ymin, ymax;
    double ax[4], ay[4];                /* the rectangle part */
    int quad;
};

static double far *vx = 0, far *vy = 0, far *xs = 0;
static struct Cap far *caps = 0;
static int nv = 0, closed = 1, filled = 1, ncaps = 0;
static double b_x0, b_y0, b_x1, b_y1;

static int alloc_mem(void)
{
    if (vx) return 1;
    vx = (double far *)farmalloc((unsigned long)SH_MAXV * sizeof(double));
    vy = (double far *)farmalloc((unsigned long)SH_MAXV * sizeof(double));
    xs = (double far *)farmalloc((unsigned long)SH_MAXV * sizeof(double));
    caps = (struct Cap far *)farmalloc((unsigned long)SH_MAXV * sizeof(struct Cap));
    if (!vx || !vy || !xs || !caps) { vx = 0; return 0; }
    return 1;
}

static void put_vertex(int i, double x, double y, double ca, double sa, double cx, double cy)
{
    vx[i] = cx + x * ca - y * sa;
    vy[i] = cy + x * sa + y * ca;
}

static int toi(double v)
{
    if (v < -30000.0) return -30000;
    if (v > 30000.0) return 30000;
    return (int)v;
}

int shape_setup(const ShapeSpec &s)
{
    double ca, sa, t, ri, dx, dy, len, nx, ny, rad;
    int i, j, n, nedges;
    struct Cap far *c;

    if (!alloc_mem()) return 0;
    ca = cos(s.angle); sa = sin(s.angle);
    closed = 1; filled = 1;
    n = s.sides;
    if (n < 3) n = 3;
    if (n > 100) n = 100;

    switch (s.type) {
    case SH_ELLIPSE:
        nv = ELL_N;
        for (i = 0; i < nv; i++) {
            t = 2.0 * PI * i / nv;
            put_vertex(i, s.rx * cos(t), s.ry * sin(t), ca, sa, s.cx, s.cy);
        }
        break;
    case SH_RECT:
        nv = 4;
        put_vertex(0, -s.rx, -s.ry, ca, sa, s.cx, s.cy);
        put_vertex(1,  s.rx, -s.ry, ca, sa, s.cx, s.cy);
        put_vertex(2,  s.rx,  s.ry, ca, sa, s.cx, s.cy);
        put_vertex(3, -s.rx,  s.ry, ca, sa, s.cx, s.cy);
        break;
    case SH_LINE:
        nv = 2; closed = 0; filled = 0;
        put_vertex(0, -s.rx, 0.0, ca, sa, s.cx, s.cy);
        put_vertex(1,  s.rx, 0.0, ca, sa, s.cx, s.cy);
        break;
    case SH_POLY:
        nv = n;
        for (i = 0; i < nv; i++) {
            t = -PI / 2.0 + 2.0 * PI * i / n;
            put_vertex(i, s.rx * cos(t), s.ry * sin(t), ca, sa, s.cx, s.cy);
        }
        break;
    default:                                    /* SH_STAR: outer and inner corners alternate */
        nv = 2 * n;
        for (i = 0; i < nv; i++) {
            t = -PI / 2.0 + PI * i / n;
            ri = (i & 1) ? STAR_INNER : 1.0;
            put_vertex(i, s.rx * ri * cos(t), s.ry * ri * sin(t), ca, sa, s.cx, s.cy);
        }
        break;
    }

    rad = s.thick / 2.0;
    ncaps = 0;
    if (s.thick > 0.0) {
        nedges = closed ? nv : nv - 1;
        for (i = 0; i < nedges; i++) {
            j = (i + 1 == nv) ? 0 : i + 1;
            c = &caps[i];
            c->px = vx[i]; c->py = vy[i]; c->qx = vx[j]; c->qy = vy[j]; c->r = rad;
            c->ymin = ((c->py < c->qy) ? c->py : c->qy) - rad;
            c->ymax = ((c->py > c->qy) ? c->py : c->qy) + rad;
            dx = c->qx - c->px; dy = c->qy - c->py;
            len = sqrt(dx * dx + dy * dy);
            c->quad = (len > 1e-9);
            if (c->quad) {
                nx = -dy / len * rad; ny = dx / len * rad;
                c->ax[0] = c->px + nx; c->ay[0] = c->py + ny;
                c->ax[1] = c->qx + nx; c->ay[1] = c->qy + ny;
                c->ax[2] = c->qx - nx; c->ay[2] = c->qy - ny;
                c->ax[3] = c->px - nx; c->ay[3] = c->py - ny;
            }
        }
        ncaps = nedges;
    }

    b_x0 = b_x1 = vx[0]; b_y0 = b_y1 = vy[0];
    for (i = 1; i < nv; i++) {
        if (vx[i] < b_x0) b_x0 = vx[i];
        if (vx[i] > b_x1) b_x1 = vx[i];
        if (vy[i] < b_y0) b_y0 = vy[i];
        if (vy[i] > b_y1) b_y1 = vy[i];
    }
    b_x0 -= rad; b_y0 -= rad; b_x1 += rad; b_y1 += rad;
    return 1;
}

void shape_bounds(double *x0, double *y0, double *x1, double *y1)
{
    *x0 = b_x0; *y0 = b_y0; *x1 = b_x1; *y1 = b_y1;
}

/* the cross-section of a thick segment with the line y = yc is one interval */
static int cap_interval(const struct Cap far *c, double yc, double *xl, double *xr)
{
    double d, dy, y1, y2, x, lo = 1e30, hi = -1e30;
    int i, j, found = 0;

    dy = yc - c->py;
    if (dy <= c->r && dy >= -c->r) {
        d = sqrt(c->r * c->r - dy * dy);
        lo = c->px - d; hi = c->px + d; found = 1;
    }
    dy = yc - c->qy;
    if (dy <= c->r && dy >= -c->r) {
        d = sqrt(c->r * c->r - dy * dy);
        if (c->qx - d < lo) lo = c->qx - d;
        if (c->qx + d > hi) hi = c->qx + d;
        found = 1;
    }
    if (c->quad)
        for (i = 0; i < 4; i++) {
            j = (i + 1) & 3;
            y1 = c->ay[i]; y2 = c->ay[j];
            if (y1 == y2) continue;
            if ((yc < y1 && yc < y2) || (yc > y1 && yc > y2)) continue;
            x = c->ax[i] + (yc - y1) * (c->ax[j] - c->ax[i]) / (y2 - y1);
            if (x < lo) lo = x;
            if (x > hi) hi = x;
            found = 1;
        }
    *xl = lo; *xr = hi;
    return found;
}

void shape_row(double yc, int want_fill, Span far *fill, int *nfill, Span far *out, int *nout)
{
    int i, j, k, m, a, b, n;
    double y1, y2, lo, hi, t, xl, xr;
    Span sp;

    *nfill = 0; *nout = 0;
    if (!vx) return;

    if (want_fill && filled) {                      /* even-odd fill: pair up the edge crossings */
        m = 0;
        for (i = 0; i < nv; i++) {
            j = (i + 1 == nv) ? 0 : i + 1;
            y1 = vy[i]; y2 = vy[j];
            if (y1 == y2) continue;
            if (y1 < y2) { lo = y1; hi = y2; } else { lo = y2; hi = y1; }
            if (yc < lo || yc >= hi) continue;
            xs[m++] = vx[i] + (yc - y1) * (vx[j] - vx[i]) / (y2 - y1);
        }
        for (i = 1; i < m; i++) {
            t = xs[i];
            for (k = i - 1; k >= 0 && xs[k] > t; k--) xs[k + 1] = xs[k];
            xs[k + 1] = t;
        }
        for (i = 0; i + 1 < m; i += 2) {
            a = toi(ceil(xs[i] - 0.5));
            b = toi(ceil(xs[i + 1] - 0.5)) - 1;
            if (a <= b && *nfill < SH_MAXSPAN) {
                fill[*nfill].x0 = a; fill[*nfill].x1 = b;
                (*nfill)++;
            }
        }
    }

    n = 0;                                          /* outline: every segment that reaches this row */
    for (i = 0; i < ncaps; i++) {
        if (yc < caps[i].ymin || yc > caps[i].ymax) continue;
        if (!cap_interval(&caps[i], yc, &xl, &xr)) continue;
        a = toi(ceil(xl - 0.5));
        b = toi(floor(xr - 0.5));
        if (a <= b && n < SH_MAXSPAN) { out[n].x0 = a; out[n].x1 = b; n++; }
    }
    for (i = 1; i < n; i++) {                       /* sort by start, then merge overlaps */
        sp = out[i];
        for (k = i - 1; k >= 0 && out[k].x0 > sp.x0; k--) out[k + 1] = out[k];
        out[k + 1] = sp;
    }
    m = 0;
    for (i = 0; i < n; i++) {
        if (m > 0 && out[i].x0 <= out[m - 1].x1 + 1) {
            if (out[i].x1 > out[m - 1].x1) out[m - 1].x1 = out[i].x1;
        } else {
            out[m++] = out[i];
        }
    }
    *nout = m;
}

/* ---------- painting a shape into the image ---------- */

static void put_span(Bitmap &bm, int y, int xa, int xb, const unsigned char *pat, int per)
{
    int c;
    while (xa <= xb) {
        c = xb - xa + 1;
        if (c > per) c = per;
        store_write(bm.handle, ((unsigned long)y * bm.w + xa) * bm.bpp, pat, (unsigned)c * bm.bpp);
        xa += c;
    }
}

static int clampi(double v)
{
    if (v < -1000000.0) return -1000000;
    if (v > 1000000.0) return 1000000;
    return (int)v;
}

int Bitmap::draw_shape(Undo &u, const ShapeSpec &s, int has_fill, const unsigned char far *fillpx,
                       const unsigned char far *outpx, int cx0, int cy0, int cx1, int cy1, Progress *pg)
{
    static unsigned char fpat[1023], opat[1023];
    static Span fs[SH_MAXSPAN], os[SH_MAXSPAN];
    double a0, b0, a1, b1;
    int x0, y0, x1, y1, y, i, k, nf, no, sa, sb, per = 1023 / bpp, b;
    Progress *p;

    if (!shape_setup(s)) { image_error = "Not enough memory"; return -1; }
    shape_bounds(&a0, &b0, &a1, &b1);
    x0 = cx0; if (clampi(floor(a0)) > x0) x0 = clampi(floor(a0));
    y0 = cy0; if (clampi(floor(b0)) > y0) y0 = clampi(floor(b0));
    x1 = cx1; if (clampi(ceil(a1)) < x1) x1 = clampi(ceil(a1));
    y1 = cy1; if (clampi(ceil(b1)) < y1) y1 = clampi(ceil(b1));
    if (x0 > x1 || y0 > y1) return 0;
    p = ((unsigned long)(x1 - x0 + 1) * (y1 - y0 + 1) > 1000000UL) ? pg : 0;

    for (k = 0; k < per * bpp; k += bpp) {
        memcpy(fpat + k, fillpx, bpp);
        memcpy(opat + k, outpx, bpp);
    }
    undo_clear(u);
    b = bm_backup(*this, u, x0, y0, x1 - x0 + 1, y1 - y0 + 1, p);
    if (b < 0) return -1;

    if (p) p->begin("Drawing shape", (unsigned long)(y1 - y0 + 1));
    for (y = y0; y <= y1; y++) {
        shape_row(y + 0.5, has_fill, fs, &nf, os, &no);
        for (i = 0; i < nf; i++) {
            sa = (fs[i].x0 < x0) ? x0 : fs[i].x0;
            sb = (fs[i].x1 > x1) ? x1 : fs[i].x1;
            put_span(*this, y, sa, sb, fpat, per);
        }
        for (i = 0; i < no; i++) {
            sa = (os[i].x0 < x0) ? x0 : os[i].x0;
            sb = (os[i].x1 > x1) ? x1 : os[i].x1;
            put_span(*this, y, sa, sb, opat, per);
        }
        if (p && !p->step((unsigned long)(y - y0 + 1)) && u.valid) {
            store_restore_rect(u, handle, w, bpp);
            undo_clear(u);
            p->end();
            image_error = "Cancelled";
            return -1;
        }
    }
    if (p) p->end();
    return u.valid ? 1 : 2;
}