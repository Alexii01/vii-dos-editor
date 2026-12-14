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
    virtual int  apply(const Effect *fx, int param, int x0, int y0, int x1, int y1, Undo &u);
    virtual int  save(const char *path, Progress *pg);
};

#endif