#include "fx.h"

static void build(int param, unsigned char far *lut)       /* param > 0: x1.25, otherwise x0.8 */
{
    int i;
    for (i = 0; i < 256; i++) {
        if (param > 0) lut[i] = (unsigned char)clamp255((i - 128) * 5 / 4 + 128);
        else           lut[i] = (unsigned char)clamp255((i - 128) * 4 / 5 + 128);
    }
}

Effect fx_contrast = { "Contrast", build };