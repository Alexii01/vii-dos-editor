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
    virtual int  save(const char *path, Progress *pg);
    virtual void build_table(const Effect *fx, int param, unsigned char far *table);
    virtual void blur_row(const unsigned char far *a, const unsigned char far *c,
                          const unsigned char far *b, unsigned char far *out, int n);
    virtual int  palette_count();
    virtual const unsigned char far *palette_rgb();
    virtual void color_bytes(int r, int g, int b, unsigned char far *out);
    virtual void color_rgb(const unsigned char far *px, int *r, int *g, int *b);

private:
    int nearest(int r, int g, int b, int prefer);
    unsigned char far *ncache;          /* blur: colour (5 bits per channel) -> nearest palette index */
    unsigned char far *nvalid;          /* one bit per cache entry: already computed? */
};

#endif