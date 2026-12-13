#include "fx.h"

static void build(int param, unsigned char far *lut)
{
    int i;
    (void)param;
    for (i = 0; i < 256; i++) lut[i] = (unsigned char)(255 - i);
}

Effect fx_invert = { "Invert", build };