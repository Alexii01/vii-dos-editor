#ifndef PIX_H
#define PIX_H

/* implemented in pix.asm */
extern "C" {
    /* the 256-entry palette -> RGB565 table used by pix_pal565 */
    void pix_set_palette(const unsigned far *lut);
    /* n screen pixels from palette indices, taking every step-th byte of src */
    void pix_pal565(const unsigned char far *src, unsigned far *dst, unsigned n, unsigned step);
    /* n screen pixels from R,G,B triples; step = bytes from one source pixel to the next */
    void pix_rgb565(const unsigned char far *src, unsigned far *dst, unsigned n, unsigned step);
    /* swaps the first and third byte of n 3-byte pixels (RGB <-> BGR) */
    void pix_swap_rb(unsigned char far *buf, unsigned n);
}

inline unsigned rgb565(int r, int g, int b)
{
    return ((unsigned)(r & 0xF8) << 8) | ((unsigned)(g & 0xFC) << 3) | ((unsigned)b >> 3);
}

#endif