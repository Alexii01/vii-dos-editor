#ifndef GFX_H
#define GFX_H

#include "pix.h"

#define SCR_W   640
#define SCR_H   480
#define CELL_W  8
#define CELL_H  16
#define COLS    80
#define ROWS    30

/* UI colours, RGB565 */
extern unsigned c_white, c_black, c_lgray, c_dgray, c_blue, c_yellow, c_red;

/* Colours are passed as long: a text background of -1 means "transparent". */
int  gfx_init(void);
void gfx_close(void);
void gfx_fill(int x, int y, int w, int h, long color);
void gfx_frame(int x, int y, int w, int h, long color);
void gfx_putline(int x, int y, const unsigned far *src, int n);     /* n pixels */
void gfx_getline(int x, int y, unsigned far *dst, int n);
void gfx_text(int x, int y, const char *s, long fg, long bg);
void gfx_window(int col, int row, int cols, int rows, const char *title);

void cursor_draw(int x, int y);
void cursor_erase(void);
void cursor_forget(void);       /* call after the screen was repainted */

#endif