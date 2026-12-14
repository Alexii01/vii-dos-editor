#ifndef PPMOUT_H
#define PPMOUT_H

#include "bitmap.h"
#include "progress.h"

/* writes any bitmap as a binary PPM (P6, 8 bits per channel): lossless for 8-bit data.
   Palette images are expanded to RGB. Returns 1 on success. */
int export_ppm(Bitmap &bm, const char *path, Progress *pg);

#endif