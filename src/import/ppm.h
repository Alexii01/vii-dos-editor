#ifndef PPM_H
#define PPM_H

#include "bitmap.h"
#include "progress.h"

Bitmap *import_ppm(const char *path, Progress *pg);

#endif