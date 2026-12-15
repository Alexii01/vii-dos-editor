#ifndef BITMAP_H
#define BITMAP_H

#include "store.h"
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

    virtual const char *ext() = 0;                      /* extension used by save() */
    virtual void prepare_display() = 0;                 /* make the screen ready to show this bitmap */
    /* n screen pixels (RGB565) of row y: the pixels x, x+step, x+2*step, ... */
    virtual int  read_row(int x, int y, int n, int step, unsigned far *dst) = 0;
    /* n pixels of row y starting at x as R,G,B bytes; dst needs room for n*3 bytes rounded up to even */
    virtual int  get_rgb(int x, int y, int n, unsigned char far *dst) = 0;
    virtual int  save(const char *path, Progress *pg) = 0;
    /* table effects: fills table[256] so that every byte of the image is replaced by table[byte] */
    virtual void build_table(const Effect *fx, int param, unsigned char far *table) = 0;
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