#ifndef GFX_H
#define GFX_H

#define SCR_W   640
#define SCR_H   480
#define CELL_W  8
#define CELL_H  16
#define COLS    80
#define ROWS    30

/* palette indices of the UI colours (chosen again whenever the image palette changes) */
extern unsigned char c_white, c_black, c_lgray, c_dgray, c_blue, c_yellow, c_red;

int  gfx_init(void);
void gfx_close(void);
void gfx_load_palette(unsigned char pal[256][3], int ncolors);
void gfx_fill(int x, int y, int w, int h, int color);
void gfx_frame(int x, int y, int w, int h, int color);
void gfx_putline(int x, int y, const unsigned char far *src, int n);
void gfx_getline(int x, int y, unsigned char far *dst, int n);
void gfx_text(int x, int y, const char *s, int fg, int bg);   /* bg < 0 = transparent */
void gfx_window(int col, int row, int cols, int rows, const char *title);

void cursor_draw(int x, int y);
void cursor_erase(void);
void cursor_forget(void);       /* call after the screen was repainted */

#endif