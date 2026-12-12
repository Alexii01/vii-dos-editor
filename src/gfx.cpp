#include <string.h>
#include <mem.h>
#include <dos.h>
#include "compat.h"
#include "dosint.h"
#include "gfx.h"

unsigned char c_white, c_black, c_lgray, c_dgray, c_blue, c_yellow, c_red;

#define UI_N 7
static const unsigned char ui_rgb[UI_N][3] = {
    {255,255,255}, {0,0,0}, {192,192,192}, {128,128,128}, {0,0,128}, {255,255,0}, {200,0,0}
};
static unsigned char *ui_idx[UI_N] = {
    &c_white, &c_black, &c_lgray, &c_dgray, &c_blue, &c_yellow, &c_red
};

static unsigned char far *vram = (unsigned char far *)MK_FP(0xA000, 0);
static unsigned char far *font = 0;
static int cur_bank = -1, bank_step = 1;
static unsigned char linebuf[SCR_W];
static unsigned char dac[768];
static unsigned char full[256][3];
static unsigned char vbe_info[256];

/* ---------- banked video memory ----------
   A 640-byte scanline can straddle a 64 KB bank border, so every access is split there. */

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

static void vram_fill(unsigned long off, int color, int n)
{
    unsigned long room;
    unsigned lo, chunk;
    while (n > 0) {
        lo = (unsigned)(off & 0xFFFFUL);
        room = 65536UL - lo;
        chunk = (room < (unsigned long)n) ? (unsigned)room : (unsigned)n;
        set_bank((int)(off >> 16));
        _fmemset(vram + lo, color, chunk);
        off += chunk; n -= chunk;
    }
}

/* ---------- init ---------- */

int gfx_init(void)
{
    unsigned gran = 64, fseg_, foff_;
    if (!vbe_set_mode(0x101)) return 0;                 /* 640x480x256 */
    if (vbe_mode_info(0x101, FP_SEG((void far *)vbe_info), FP_OFF((void far *)vbe_info))) {
        gran = vbe_info[4] | ((unsigned)vbe_info[5] << 8);   /* window granularity in KB */
        if (gran == 0 || gran > 64) gran = 64;
    }
    bank_step = 64 / gran;
    cur_bank = -1;
    vga_get_font16(&fseg_, &foff_);
    font = (unsigned char far *)MK_FP(fseg_, foff_);
    return 1;
}

void gfx_close(void)
{
    vga_text_mode();
}

/* The image palette goes first, the UI colours take the free slots after it. */
void gfx_load_palette(unsigned char pal[256][3], int ncolors)
{
    int i, j, k, next = ncolors, best;
    long bd, d, dr, dg, db;

    for (i = 0; i < 256; i++)
        for (j = 0; j < 3; j++)
            full[i][j] = (i < ncolors) ? pal[i][j] : 0;

    for (k = 0; k < UI_N; k++) {
        if (next < 256) {
            for (j = 0; j < 3; j++) full[next][j] = ui_rgb[k][j];
            *ui_idx[k] = (unsigned char)next;
            next++;
        } else {                                        /* palette is full: nearest colour */
            best = 0; bd = 0x7FFFFFFFL;
            for (i = 0; i < ncolors; i++) {
                dr = (int)pal[i][0] - ui_rgb[k][0];
                dg = (int)pal[i][1] - ui_rgb[k][1];
                db = (int)pal[i][2] - ui_rgb[k][2];
                d = dr * dr + dg * dg + db * db;
                if (d < bd) { bd = d; best = i; }
            }
            *ui_idx[k] = (unsigned char)best;
        }
    }
    for (i = 0; i < 256; i++)
        for (j = 0; j < 3; j++)
            dac[i * 3 + j] = full[i][j] >> 2;           /* DAC registers are 6 bit */
    vga_set_palette(FP_SEG((void far *)dac), FP_OFF((void far *)dac));
}

/* ---------- primitives ---------- */

void gfx_putline(int x, int y, const unsigned char far *src, int n)
{
    if (y < 0 || y >= SCR_H) return;
    if (x < 0) { src -= x; n += x; x = 0; }
    if (x + n > SCR_W) n = SCR_W - x;
    if (n <= 0) return;
    vram_write((unsigned long)y * SCR_W + x, src, n);
}

void gfx_getline(int x, int y, unsigned char far *dst, int n)
{
    if (y < 0 || y >= SCR_H) return;
    if (x < 0) { dst -= x; n += x; x = 0; }
    if (x + n > SCR_W) n = SCR_W - x;
    if (n <= 0) return;
    vram_read((unsigned long)y * SCR_W + x, dst, n);
}

void gfx_fill(int x, int y, int w, int h, int color)
{
    int r;
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > SCR_W) w = SCR_W - x;
    if (y + h > SCR_H) h = SCR_H - y;
    if (w <= 0 || h <= 0) return;
    for (r = 0; r < h; r++)
        vram_fill((unsigned long)(y + r) * SCR_W + x, color, w);
}

void gfx_frame(int x, int y, int w, int h, int color)
{
    gfx_fill(x, y, w, 1, color);
    gfx_fill(x, y + h - 1, w, 1, color);
    gfx_fill(x, y, 1, h, color);
    gfx_fill(x + w - 1, y, 1, h, color);
}

/* One scanline of the whole string is built, then written once. */
void gfx_text(int x, int y, const char *s, int fg, int bg)
{
    int n = strlen(s), r, i, b;
    unsigned char bits;
    unsigned char *p;
    if (x + n * CELL_W > SCR_W) n = (SCR_W - x) / CELL_W;
    if (n <= 0 || !font) return;
    for (r = 0; r < CELL_H; r++) {
        if (bg < 0) gfx_getline(x, y + r, linebuf, n * CELL_W);
        for (i = 0; i < n; i++) {
            bits = font[(unsigned)(unsigned char)s[i] * 16 + r];
            p = linebuf + i * CELL_W;
            for (b = 0; b < 8; b++) {
                if (bits & (0x80 >> b)) p[b] = (unsigned char)fg;
                else if (bg >= 0) p[b] = (unsigned char)bg;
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
   The background under it is saved and restored, so it works with any palette. */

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
static unsigned char cur_save[CUR_H][CUR_W];
static int cur_x, cur_y, cur_cw, cur_ch, cur_drawn = 0;

void cursor_draw(int x, int y)
{
    int r, c;
    unsigned char line[CUR_W];
    char ch;
    cur_x = x; cur_y = y;
    cur_cw = (x + CUR_W > SCR_W) ? SCR_W - x : CUR_W;
    cur_ch = (y + CUR_H > SCR_H) ? SCR_H - y : CUR_H;
    if (cur_cw <= 0 || cur_ch <= 0) return;
    for (r = 0; r < cur_ch; r++) {
        gfx_getline(x, y + r, cur_save[r], cur_cw);
        memcpy(line, cur_save[r], cur_cw);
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