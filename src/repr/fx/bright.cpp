#include "fx.h"

static void build(int param, unsigned char far *lut)       /* param = amount added */
{
    int i;
    for (i = 0; i < 256; i++) lut[i] = (unsigned char)clamp255(i + param);
}

Effect fx_bright = { "Brightness", build };