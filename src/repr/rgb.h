#ifndef RGB_H
#define RGB_H

#include "bitmap.h"

#define RGB_MAX_W 20000         /* a row of 24-bit BMP pixels must stay below 64 KB */

/* true-colour image: three bytes per pixel, R,G,B */
class Rgb : public Bitmap {
public:
    Rgb();
    virtual ~Rgb();

    virtual const char *ext();
    virtual void prepare_display();
    virtual int  read_row(int x, int y, int n, int step, unsigned far *dst);
    virtual int  get_rgb(int x, int y, int n, unsigned char far *dst);
    virtual int  save(const char *path, Progress *pg);
    virtual void build_table(const Effect *fx, int param, unsigned char far *table);
    virtual void blur_row(const unsigned char far *a, const unsigned char far *c,
                          const unsigned char far *b, unsigned char far *out, int n);
    virtual void color_bytes(int r, int g, int b, unsigned char far *out);
    virtual void color_rgb(const unsigned char far *px, int *r, int *g, int *b);
};

#endif