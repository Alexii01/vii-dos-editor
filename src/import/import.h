#ifndef IMPORT_H
#define IMPORT_H

#include "bitmap.h"
#include "progress.h"

/* file masks the import dialog lists, 0-terminated */
extern const char *import_patterns[];

/* picks an importer by file extension. Returns a new bitmap (the caller owns it)
   or 0 with image_error set. pg may be 0. */
Bitmap *import_file(const char *path, Progress *pg);

#endif