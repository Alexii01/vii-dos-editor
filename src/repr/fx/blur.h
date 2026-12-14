#ifndef BLUR_H
#define BLUR_H

#include "bitmap.h"

#define BLUR_K 256              /* pixels per column strip: the blur works on strips of this width */

/* 3x3 box blur of the rectangle. Needs the undo backup (it is the source of the original pixels).
   1 = done, 2 = done but no undo (not reachable here), -1 = failed or cancelled. p may be 0. */
int blur_run(Bitmap &bm, int x0, int y0, int x1, int y1, Undo &u, Progress *p);

#endif