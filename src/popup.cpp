#include <string.h>
#include "gfx.h"
#include "popup.h"

Popup::Popup()
{
    visible = 0; title = ""; lines = 0; n = 0; fullscreen = 0;
}

void Popup::show(const char *title_, const char **lines_, int n_, int fullscreen_)
{
    title = title_; lines = lines_; n = n_; fullscreen = fullscreen_;
    visible = 1;
}

void Popup::hide()
{
    visible = 0;
}

void Popup::draw()
{
    int i, l, maxlen = strlen(title), bw, bh, left, top;
    for (i = 0; i < n; i++) {
        l = strlen(lines[i]);
        if (l > maxlen) maxlen = l;
    }
    bw = maxlen + 4;
    bh = n + 3;
    left = (COLS - bw) / 2;
    top = (ROWS - bh) / 2;
    if (fullscreen) gfx_fill(0, 0, SCR_W, SCR_H, c_dgray);
    gfx_window(left, top, bw, bh, title);
    for (i = 0; i < n; i++)
        gfx_text((left + 2) * CELL_W, (top + 2 + i) * CELL_H, lines[i], c_black, -1);
}