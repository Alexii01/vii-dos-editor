#ifndef BMP_H
#define BMP_H

#include "bitmap.h"
#include "progress.h"

Bitmap *import_bmp(const char *path, Progress *pg);

#endif