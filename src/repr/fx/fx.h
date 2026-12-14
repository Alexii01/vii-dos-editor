#ifndef FX_H
#define FX_H

/* An effect is either a per-channel table (FX_TABLE) or a neighbourhood effect (FX_BLUR).
   A table effect treats every colour channel the same way: new_value = lut[old_value].
   Palette images apply it to the palette entries, RGB images to every byte of every pixel.
   To add a table effect: one new file like bright.cpp, one extern line here,
   one menu entry and key in ui.cpp. */
enum { FX_TABLE = 0, FX_BLUR = 1 };

struct Effect {
    const char *name;
    void (*build)(int param, unsigned char far *lut);   /* 0 for neighbourhood effects */
    int kind;                                           /* left out in bright.cpp etc.: FX_TABLE */
};

extern Effect fx_bright;
extern Effect fx_contrast;
extern Effect fx_invert;
extern Effect fx_blur;

inline int clamp255(int v) { return v < 0 ? 0 : (v > 255 ? 255 : v); }

#endif