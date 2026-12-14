#include <stdio.h>
#include <alloc.h>
#include "bitmap.h"
#include "progress.h"
#include "ppmout.h"

#define CHUNK_PIX 2048          /* pixels converted per call */

int export_ppm(Bitmap &bm, const char *path, Progress *pg)
{
    FILE *f;
    unsigned char *buf;
    int y, x, c, ok = 1;

    buf = (unsigned char *)farmalloc((unsigned long)CHUNK_PIX * 3 + 4);
    if (!buf) { image_error = "Not enough memory"; return 0; }
    f = fopen(path, "wb");
    if (!f) { farfree(buf); image_error = "Cannot create file"; return 0; }
    if (fprintf(f, "P6\n%d %d\n255\n", bm.w, bm.h) < 0) { ok = 0; image_error = "Write error"; }

    if (pg) pg->begin("Exporting PPM", (unsigned long)bm.h);
    for (y = 0; y < bm.h && ok; y++) {
        for (x = 0; x < bm.w && ok; x += c) {
            c = bm.w - x;
            if (c > CHUNK_PIX) c = CHUNK_PIX;
            if (!bm.get_rgb(x, y, c, buf)) {
                image_error = "Extended memory error"; ok = 0; break;
            }
            if (fwrite(buf, 1, (size_t)c * 3, f) != (size_t)c * 3) {
                image_error = "Write error"; ok = 0; break;
            }
        }
        if (ok && pg && !pg->step((unsigned long)(y + 1))) { image_error = "Cancelled"; ok = 0; }
    }
    if (pg) pg->end();
    fclose(f);
    farfree(buf);
    if (!ok) remove(path);
    return ok;
}