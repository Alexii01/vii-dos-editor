#ifndef SHAPE_H
#define SHAPE_H

enum { SH_ELLIPSE = 0, SH_RECT = 1, SH_LINE = 2, SH_POLY = 3, SH_STAR = 4 };

/* A shape in continuous coordinates: pixel (i,j) covers [i,i+1) x [j,j+1).
   The same description is drawn into the image and, scaled, as the on-screen preview. */
struct ShapeSpec {
    int type;
    double cx, cy;              /* centre */
    double rx, ry;              /* half sizes before the turn; a line only uses rx (half its length) */
    double angle;               /* radians, clockwise on the screen */
    int sides;                  /* polygon sides / star points, 3..100 */
    double thick;               /* outline width; 0 = no outline */
};

struct Span { int x0, x1; };    /* the pixels x0..x1, both included */

#define SH_MAXV    200          /* vertices (a star with 100 points has 200) */
#define SH_MAXSPAN 256

/* Prepares the shape for drawing; 0 = no memory. Only one shape is prepared at a time. */
int  shape_setup(const ShapeSpec &s);

/* the rectangle that contains the prepared shape, outline included */
void shape_bounds(double *x0, double *y0, double *x1, double *y1);

/* The spans of the pixel row whose centre line is yc (pass row + 0.5): the fill first (only
   when want_fill is set and the shape has a fill), then the outline, which is painted over it. */
void shape_row(double yc, int want_fill, Span far *fill, int *nfill, Span far *out, int *nout);

#endif