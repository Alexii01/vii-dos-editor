#ifndef BITMAP_H
#define BITMAP_H

#include "store.h"
#include "fx.h"

class Progress;

/* Common base of every pixel representation. It owns the extended-memory block
   and everything that only needs "bpp bytes per pixel": rotation and undo.
   A representation says how pixels look on screen, how effects change them
   and how they are saved. */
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
    int  rotate(int clockwise);
    void set_file(const char *path);    /* remembers name and file, marks the bitmap as saved */

    virtual const char *ext() = 0;                      /* extension used by save() */
    virtual void prepare_display() = 0;                 /* make the screen ready to show this bitmap */
    /* n screen pixels (RGB565, one unsigned each) of row y: the pixels x, x+step, x+2*step, ... */
    virtual int  read_row(int x, int y, int n, int step, unsigned far *dst) = 0;
     /* n pixels of row y starting at x as R,G,B bytes (3 per pixel);
        dst needs room for n*3 bytes rounded up to even */
    virtual int  get_rgb(int x, int y, int n, unsigned char far *dst) = 0;
    /* 0 = nothing changed, 1 = applied, 2 = applied but no memory for undo */
    virtual int  apply(const Effect *fx, int param, int x0, int y0, int x1, int y1, Undo &u) = 0;
    virtual int  save(const char *path, Progress *pg) = 0;

protected:
    int apply_table(const unsigned char far *table, int x0, int y0, int x1, int y1, Undo &u);
};

/* 1 = undone, 0 = nothing to undo, -1 = no memory (the undo stays available) */
int undo_apply(Bitmap &bm, Undo &u);

/* shared far-heap buffer for raw pixel rows (allocated on first use, 21 KB) */
unsigned char far *bm_rawbuf(void);

#endif