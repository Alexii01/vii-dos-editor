#include <string.h>
#include <mem.h>
#include <dos.h>
#include "compat.h"
#include "dosint.h"
#include "gfx.h"

unsigned c_white, c_black, c_lgray, c_dgray, c_blue, c_yellow, c_red;

static unsigned char far *vram = (unsigned char far *)MK_FP(0xA000, 0);
static unsigned char far *font = 0;
static int cur_bank = -1, bank_step = 1;
static unsigned pitch = SCR_W * 2;              /* bytes per scanline, read from the VBE mode info */
static unsigned linebuf[SCR_W];
static unsigned fillrow[SCR_W];                 /* one row of the last fill colour */
static unsigned fillcolor = 0;
static int fillok = 0;
static unsigned char vbe_info[256];

#define OFF(x, y) ((unsigned long)(y) * pitch + (unsigned long)(x) * 2UL)

/* ---------- banked video memory ----------
   Pixels are 2 bytes and bank borders are multiples of 64 KB, so a pixel never
   straddles one; a run of pixels is split where it crosses the border. */

static void set_bank(int b)
{
    if (b != cur_bank) {
        vbe_set_bank(b * bank_step);
        cur_bank = b;
    }
}

static void vram_write(unsigned long off, const unsigned char far *src, int n)
{
    unsigned long room;
    unsigned lo, chunk;
    while (n > 0) {
        lo = (unsigned)(off & 0xFFFFUL);
        room = 65536UL - lo;
        chunk = (room < (unsigned long)n) ? (unsigned)room : (unsigned)n;
        set_bank((int)(off >> 16));
        _fmemcpy(vram + lo, src, chunk);
        src += chunk; off += chunk; n -= chunk;
    }
}

static void vram_read(unsigned long off, unsigned char far *dst, int n)
{
    unsigned long room;
    unsigned lo, chunk;
    while (n > 0) {
        lo = (unsigned)(off & 0xFFFFUL);
        room = 65536UL - lo;
        chunk = (room < (unsigned long)n) ? (unsigned)room : (unsigned)n;
        set_bank((int)(off >> 16));
        _fmemcpy(dst, vram + lo, chunk);
        dst += chunk; off += chunk; n -= chunk;
    }
}

/* ---------- init ---------- */

#define MODE 0x111                      /* 640x480, 64K colours (5:6:5) */

int gfx_init(void)
{
    unsigned gran, attr, fseg_, foff_;

    if (!vbe_mode_info(MODE, FP_SEG((void far *)vbe_info), FP_OFF((void far *)vbe_info)))
        return 0;
    attr = vbe_info[0] | ((unsigned)vbe_info[1] << 8);
    if (!(attr & 1)) return 0;                                      /* mode not supported */
    if (vbe_info[0x19] != 16 || vbe_info[0x1F] != 5 ||              /* bits per pixel, R, G, B sizes */
        vbe_info[0x21] != 6 || vbe_info[0x23] != 5)
        return 0;
    gran = vbe_info[4] | ((unsigned)vbe_info[5] << 8);              /* window granularity in KB */
    if (gran == 0 || gran > 64) gran = 64;
    pitch = vbe_info[0x10] | ((unsigned)vbe_info[0x11] << 8);
    if (pitch == 0) pitch = SCR_W * 2;
    if (!vbe_set_mode(MODE)) return 0;
    bank_step = 64 / gran;
    cur_bank = -1;
    fillok = 0;
    vga_get_font16(&fseg_, &foff_);
    font = (unsigned char far *)MK_FP(fseg_, foff_);

    c_white  = rgb565(255, 255, 255);
    c_black  = rgb565(0, 0, 0);
    c_lgray  = rgb565(192, 192, 192);
    c_dgray  = rgb565(128, 128, 128);
    c_blue   = rgb565(0, 0, 128);
    c_yellow = rgb565(255, 255, 0);
    c_red    = rgb565(200, 0, 0);
    return 1;
}

void gfx_close(void)
{
    vga_text_mode();
}

/* ---------- primitives ---------- */

void gfx_putline(int x, int y, const unsigned far *src, int n)
{
    if (y < 0 || y >= SCR_H) return;
    if (x < 0) { src -= x; n += x; x = 0; }
    if (x + n > SCR_W) n = SCR_W - x;
    if (n <= 0) return;
    vram_write(OFF(x, y), (const unsigned char far *)src, n * 2);
}

void gfx_getline(int x, int y, unsigned far *dst, int n)
{
    if (y < 0 || y >= SCR_H) return;
    if (x < 0) { dst -= x; n += x; x = 0; }
    if (x + n > SCR_W) n = SCR_W - x;
    if (n <= 0) return;
    vram_read(OFF(x, y), (unsigned char far *)dst, n * 2);
}

void gfx_fill(int x, int y, int w, int h, long color)
{
    int r, i;
    unsigned c = (unsigned)color;
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > SCR_W) w = SCR_W - x;
    if (y + h > SCR_H) h = SCR_H - y;
    if (w <= 0 || h <= 0) return;
    if (!fillok || fillcolor != c) {
        for (i = 0; i < SCR_W; i++) fillrow[i] = c;
        fillcolor = c;
        fillok = 1;
    }
    for (r = 0; r < h; r++)
        vram_write(OFF(x, y + r), (const unsigned char far *)fillrow, w * 2);
}

void gfx_frame(int x, int y, int w, int h, long color)
{
    gfx_fill(x, y, w, 1, color);
    gfx_fill(x, y + h - 1, w, 1, color);
    gfx_fill(x, y, 1, h, color);
    gfx_fill(x + w - 1, y, 1, h, color);
}

/* One scanline of the whole string is built, then written once. bg = -1: transparent. */
void gfx_text(int x, int y, const char *s, long fg, long bg)
{
    int n = strlen(s), r, i, b;
    unsigned char bits;
    unsigned *p;
    unsigned f = (unsigned)fg, g = (unsigned)bg;
    if (x + n * CELL_W > SCR_W) n = (SCR_W - x) / CELL_W;
    if (n <= 0 || !font) return;
    for (r = 0; r < CELL_H; r++) {
        if (bg == -1L) gfx_getline(x, y + r, linebuf, n * CELL_W);
        for (i = 0; i < n; i++) {
            bits = font[(unsigned)(unsigned char)s[i] * 16 + r];
            p = linebuf + i * CELL_W;
            for (b = 0; b < 8; b++) {
                if (bits & (0x80 >> b)) p[b] = f;
                else if (bg != -1L) p[b] = g;
            }
        }
        gfx_putline(x, y + r, linebuf, n * CELL_W);
    }
}

void gfx_window(int col, int row, int cols, int rows, const char *title)
{
    int x = col * CELL_W, y = row * CELL_H;
    gfx_fill(x, y, cols * CELL_W, rows * CELL_H, c_lgray);
    gfx_frame(x, y, cols * CELL_W, rows * CELL_H, c_black);
    gfx_fill(x + 1, y + 1, cols * CELL_W - 2, CELL_H, c_blue);
    gfx_text(x + CELL_W, y + 1, title, c_white, -1);
}

/* ---------- software mouse cursor ----------
   The background under it is saved and restored. */

#define CUR_W 11
#define CUR_H 16
static const char *arrow[CUR_H] = {
    "X          ",
    "XX         ",
    "X.X        ",
    "X..X       ",
    "X...X      ",
    "X....X     ",
    "X.....X    ",
    "X......X   ",
    "X.......X  ",
    "X........X ",
    "X.....XXXXX",
    "X..X..X    ",
    "X.X X..X   ",
    "XX  X..X   ",
    "X    X..X  ",
    "     XXXX  "
};
static unsigned cur_save[CUR_H][CUR_W];
static int cur_x, cur_y, cur_cw, cur_ch, cur_drawn = 0;

void cursor_draw(int x, int y)
{
    int r, c;
    unsigned line[CUR_W];
    char ch;
    cur_x = x; cur_y = y;
    cur_cw = (x + CUR_W > SCR_W) ? SCR_W - x : CUR_W;
    cur_ch = (y + CUR_H > SCR_H) ? SCR_H - y : CUR_H;
    if (cur_cw <= 0 || cur_ch <= 0) return;
    for (r = 0; r < cur_ch; r++) {
        gfx_getline(x, y + r, cur_save[r], cur_cw);
        memcpy(line, cur_save[r], cur_cw * 2);
        for (c = 0; c < cur_cw; c++) {
            ch = arrow[r][c];
            if (ch == 'X') line[c] = c_black;
            else if (ch == '.') line[c] = c_white;
        }
        gfx_putline(x, y + r, line, cur_cw);
    }
    cur_drawn = 1;
}

void cursor_erase(void)
{
    int r;
    if (!cur_drawn) return;
    for (r = 0; r < cur_ch; r++)
        gfx_putline(cur_x, cur_y + r, cur_save[r], cur_cw);
    cur_drawn = 0;
}

void cursor_forget(void)
{
    cur_drawn = 0;
}