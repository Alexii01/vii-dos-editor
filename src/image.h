#ifndef IMAGE_H
#define IMAGE_H

struct Image {
    int w, h;
    unsigned handle;                    /* XMS block with w*h palette indices, row after row, top to bottom */
    unsigned char pal[256][3];          /* R,G,B 0..255 */
    int ncolors;
    char name[9];                       /* file name without extension */
    int is_new;
};

/* backup of what the last action changed */
struct Undo {
    int valid, x, y, w, h;
    int rot;                            /* 0 = pixel backup, +1 = last action was a right turn, -1 = left */
    unsigned handle;                    /* XMS block with the backed-up rectangle */
};

enum { FX_BRIGHT = 0, FX_CONTRAST = 1, FX_INVERT = 2 };

extern const char *image_error;         /* reason of the last failure */

void image_init(Image &im);
void image_free(Image &im);
int  image_new(Image &im, int w, int h);                /* white canvas */
int  image_load_bmp(Image &im, const char *path);       /* im is untouched on failure */
int  image_save_bmp(const Image &im, const char *path);

/* reads n pixels of row y starting at x. dst needs room for n rounded up to an even number. */
int  image_read(const Image &im, int x, int y, int n, unsigned char far *dst);

int  image_rotate(Image &im, int clockwise);            /* swaps width and height */

/* 0 = nothing changed, 1 = applied, 2 = applied but there was no memory for undo */
int  image_effect(Image &im, Undo &u, int x0, int y0, int x1, int y1, int kind, int param);

void undo_init(Undo &u);
void undo_clear(Undo &u);
void undo_set_rotation(Undo &u, int clockwise);
int  undo_apply(Image &im, Undo &u);    /* 1 = undone, 0 = nothing to undo, -1 = no memory (undo kept) */

#endif