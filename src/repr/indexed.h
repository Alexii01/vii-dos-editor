#ifndef INDEXED_H
#define INDEXED_H

#include "bitmap.h"

/* 8-bit palette image: every pixel is an index into pal[] */
class Indexed : public Bitmap {
public:
    unsigned char pal[256][3];          /* R,G,B 0..255 */
    int ncolors;

    Indexed();
    virtual ~Indexed();
    int create(int w_, int h_);         /* white canvas with a grey ramp */

    virtual const char *ext();
    virtual void prepare_display();
    virtual int  read_row(int x, int y, int n, int step, unsigned far *dst);
    virtual int  get_rgb(int x, int y, int n, unsigned char far *dst);
    virtual int  apply(const Effect *fx, int param, int x0, int y0, int x1, int y1, Undo &u);
    virtual int  save(const char *path, Progress *pg);

private:
    int nearest(int r, int g, int b, int prefer);
};

#endif
