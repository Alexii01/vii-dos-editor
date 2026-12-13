#ifndef LE_H
#define LE_H

/* little-endian helpers for file headers */
inline unsigned rd16(const unsigned char *p) { return p[0] | ((unsigned)p[1] << 8); }
inline long rd32(const unsigned char *p) { return (long)rd16(p) | ((long)rd16(p + 2) << 16); }
inline void wr16(unsigned char *p, unsigned v) { p[0] = v & 0xFF; p[1] = v >> 8; }
inline void wr32(unsigned char *p, long v)
{
    wr16(p, (unsigned)(v & 0xFFFFL));
    wr16(p + 2, (unsigned)(v >> 16));
}

#endif