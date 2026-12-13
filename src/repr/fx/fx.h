#ifndef FX_H
#define FX_H

/* An effect that treats every colour channel the same way is a 256-entry table:
   new_value = lut[old_value]. Palette images apply it to the palette entries,
   RGB images to every byte of every pixel.
   To add an effect: one new file like bright.cpp, one extern line here,
   one menu entry and key in ui.cpp. */
struct Effect {
    const char *name;
    void (*build)(int param, unsigned char far *lut);
};

extern Effect fx_bright;
extern Effect fx_contrast;
extern Effect fx_invert;

inline int clamp255(int v) { return v < 0 ? 0 : (v > 255 ? 255 : v); }

#endif