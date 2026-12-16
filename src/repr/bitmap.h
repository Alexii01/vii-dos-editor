#ifndef BITMAP_H
#define BITMAP_H

#include "store.h"
#include "shape.h"
#include "fx.h"

class Progress;

/* Common base of every pixel representation. It owns the extended-memory block and
   everything that only needs "bpp bytes per pixel": rotation, flips, undo, the effect
   drivers. A representation says how pixels look on screen, how colours change and how
   it is saved.

   Editing functions return: 1 = done, 2 = done but there was no memory for undo,
   0 = nothing changed, -1 = failed or cancelled (image_error says why; the image is unchanged).
   pg may be 0. A bar is shown when the area has more than a million pixels. */
class Bitmap {
public:
    int w, h, bpp;
    unsigned handle;
    char name[9];                       /* base name, upper case */
    char file[13];                      /* file name with extension, "" for a new canvas */
    int is_new;

    Bitmap(int bytes_per_pixel);
    virtual ~Bitmap();

    int  alloc(int w_, int h_);         /* gets the storage; 0 = failed (image_error says why) */
    void set_file(const char *path);    /* remembers name and file, marks the bitmap as saved */

    int  apply(const Effect *fx, int param, int x0, int y0, int x1, int y1, Undo &u, Progress *pg);
    int  flip(int vertical, int x0, int y0, int x1, int y1, Undo &u, Progress *pg);
    /* turns the pixels of the area by 90 degrees around its centre; the turned block is
       returned in n* (clipped to the image) */
    int  rotate_sel(int clockwise, int x0, int y0, int x1, int y1, Undo &u, Progress *pg,
                    int *nx0, int *ny0, int *nx1, int *ny1);
    int  rotate(int clockwise, Progress *pg = 0);       /* the whole image: 1 = done, 0 = failed */
        /* Drawing. Colours are converted with color_bytes() first. The clip rectangle cx0,cy0-cx1,cy1
       must lie inside the image. Strokes and fills are saved with a tile backup (see store.h). */
    int  stroke_begin(Undo &u);                         /* 1 = undo available, 0 = draw without undo */
    int  stroke_end(Undo &u);                           /* 1 = the stroke can be undone */
    /* paints a disc of radius r; the painted rectangle is returned in b*; 0 = nothing painted */
    int  disc(Undo &u, int cx, int cy, int r, const unsigned char far *px,
              int cx0, int cy0, int cx1, int cy1, int *bx0, int *by0, int *bx1, int *by1);
    /* discs along a line, close enough to leave no gaps */
    int  stroke_line(Undo &u, int x0, int y0, int x1, int y1, int r, const unsigned char far *px,
                     int cx0, int cy0, int cx1, int cy1, int *bx0, int *by0, int *bx1, int *by1);
    /* flood fill from (sx,sy); every channel within tol of the seed colour matches.
       1 = filled, 2 = filled without undo, 0 = nothing to do, -1 = failed or cancelled */
    int  flood(Undo &u, int sx, int sy, const unsigned char far *newpx, int tol,
               int cx0, int cy0, int cx1, int cy1, Progress *pg);
    /* paints a shape (see shape.h). has_fill = 0: outline only. Clipped to cx0,cy0-cx1,cy1 (inside the image).
       1 = done, 2 = done without undo, 0 = nothing to paint, -1 = failed or cancelled */
    int  draw_shape(Undo &u, const ShapeSpec &s, int has_fill, const unsigned char far *fillpx,
                    const unsigned char far *outpx, int cx0, int cy0, int cx1, int cy1, Progress *pg);

    virtual const char *ext() = 0;                      /* extension used by save() */
    virtual void prepare_display() = 0;                 /* make the screen ready to show this bitmap */
    /* n screen pixels (RGB565) of row y: the pixels x, x+step, x+2*step, ... */
    virtual int  read_row(int x, int y, int n, int step, unsigned far *dst) = 0;
    /* n pixels of row y starting at x as R,G,B bytes; dst needs room for n*3 bytes rounded up to even */
    virtual int  get_rgb(int x, int y, int n, unsigned char far *dst) = 0;
    virtual int  save(const char *path, Progress *pg) = 0;
    /* table effects: fills table[256] so that every byte of the image is replaced by table[byte] */
    virtual void build_table(const Effect *fx, int param, unsigned char far *table) = 0;
    /* the bytes that represent a colour in this image (the nearest palette index, or R,G,B) */
    virtual void color_bytes(int r, int g, int b, unsigned char far *out) = 0;
    /* the colour that the bytes of one pixel stand for */
    virtual void color_rgb(const unsigned char far *px, int *r, int *g, int *b) = 0;
    /* palette images: the number of colours and the palette as R,G,B triples; 0 and 0 for true colour */
    virtual int palette_count() { return 0; }
    virtual const unsigned char far *palette_rgb() { return 0; }
    /* blur: a, c, b are the rows above, at and below, each n+2 pixels (one extra on both sides) */
    virtual void blur_row(const unsigned char far *a, const unsigned char far *c,
                          const unsigned char far *b, unsigned char far *out, int n) = 0;
};

/* backs a rectangle up for undo: 1 = ok, 0 = no memory (no undo), -1 = cancelled */
int bm_backup(Bitmap &bm, Undo &u, int x0, int y0, int rw, int rh, Progress *p);

/* 1 = undone, 0 = nothing to undo, -1 = no memory (the undo stays available) */
int undo_apply(Bitmap &bm, Undo &u, Progress *pg = 0);

/* shared far-heap buffer for raw pixel rows (allocated on first use, 21 KB) */
unsigned char far *bm_rawbuf(void);

#endif