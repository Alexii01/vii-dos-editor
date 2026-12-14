#include <string.h>
#include "import.h"
#include "bmp.h"
#include "ppm.h"

const char *import_patterns[] = { "*.BMP", "*.PPM", 0 };

Bitmap *import_file(const char *path, Progress *pg)
{
    const char *dot = strrchr(path, '.');
    if (dot && stricmp(dot, ".BMP") == 0) return import_bmp(path, pg);
    if (dot && stricmp(dot, ".PPM") == 0) return import_ppm(path, pg);
    image_error = "Unknown file type";
    return 0;
}