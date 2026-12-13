#include <string.h>
#include "import.h"
#include "bmp.h"

const char *import_patterns[] = { "*.BMP", 0 };

Bitmap *import_file(const char *path, Progress *pg)
{
    const char *dot = strrchr(path, '.');
    if (dot && stricmp(dot, ".BMP") == 0) return import_bmp(path, pg);
    image_error = "Unknown file type";
    return 0;
}