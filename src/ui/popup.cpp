#include <stdio.h>
#include <string.h>
#include "gfx.h"
#include "popup.h"

Popup::Popup()
{
    visible = 0; title = ""; lines = 0; n = 0; fullscreen = 0; top = 0;
}

void Popup::show(const char *title_, const char **lines_, int n_, int fullscreen_)
{
    title = title_; lines = lines_; n = n_; fullscreen = fullscreen_;
    top = 0;
    visible = 1;
}

void Popup::hide()
{
    visible = 0;
}

int Popup::rows_visible()
{
    return (n > ROWS - 3) ? ROWS - 3 : n;       /* the window needs three more rows */
}

int Popup::scrollable()
{
    return n > rows_visible();
}

void Popup::scroll(int delta)
{
    top += delta;
    if (top > n - rows_visible()) top = n - rows_visible();
    if (top < 0) top = 0;
}

void Popup::draw()
{
    static const char hint[] = "Up/Down PgUp/PgDn scroll, other key closes";
    int i, l, vis = rows_visible(), maxlen = strlen(title) + 20, bw, bh, left, tp;
    char tbuf[80];

    for (i = 0; i < n; i++) {
        l = strlen(lines[i]);
        if (l > maxlen) maxlen = l;
    }
    if (n > vis && maxlen < (int)strlen(hint)) maxlen = strlen(hint);
    bw = maxlen + 4;
    if (bw > COLS) bw = COLS;
    bh = vis + 3;
    left = (COLS - bw) / 2;
    tp = (ROWS - bh) / 2;

    if (fullscreen) gfx_fill(0, 0, SCR_W, SCR_H, c_dgray);
    if (n > vis) sprintf(tbuf, "%s (%d-%d of %d)", title, top + 1, top + vis, n);
    else         strcpy(tbuf, title);
    gfx_window(left, tp, bw, bh, tbuf);
    for (i = 0; i < vis; i++)
        gfx_text((left + 2) * CELL_W, (tp + 2 + i) * CELL_H, lines[top + i], c_black, -1);
    if (n > vis)
        gfx_text((left + 2) * CELL_W, (tp + 2 + vis) * CELL_H, hint, c_black, -1);
}