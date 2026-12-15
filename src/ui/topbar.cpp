#include <stdio.h>
#include <string.h>
#include "gfx.h"
#include "topbar.h"

#define CHIP       14
#define CHIP_STEP  20

TopBar::TopBar()
{
    visible = 1; n = 0; nchips = 0; next_col = 0;
}

void TopBar::add(Menu *m)
{
    if (n >= 4) return;
    m->col = next_col;
    next_col += strlen(m->title) + 2;       /* title is drawn as " File " */
    menus[n++] = m;
}

void TopBar::add_chip(Chip *c)
{
    if (nchips < 4) chips[nchips++] = c;
}

Menu *TopBar::open_menu()
{
    int i;
    for (i = 0; i < n; i++)
        if (menus[i]->opened) return menus[i];
    return 0;
}

void TopBar::close_all()
{
    int i;
    for (i = 0; i < n; i++) menus[i]->close();
}

void TopBar::toggle(int i)
{
    int was = menus[i]->opened;
    close_all();
    if (!was) menus[i]->open();
}

int TopBar::click(int x, int y)
{
    int i, c, idx, cx, top_row = visible ? 1 : 0;
    Menu *m = open_menu();
    Action fn;

    if (visible && y < CELL_H) {
        for (i = 0; i < nchips; i++) {              /* the colour squares */
            cx = SCR_W - 8 - (nchips - i) * CHIP_STEP;
            if (x >= cx && x < cx + CHIP_STEP) {
                close_all();
                chips[i]->click();
                return 1;
            }
        }
        c = x / CELL_W;
        for (i = 0; i < n; i++)
            if (c >= menus[i]->col && c < menus[i]->col + (int)strlen(menus[i]->title) + 2) {
                toggle(i);
                return 1;
            }
        close_all();
        return 1;
    }
    if (m) {
        idx = m->item_at(x, y, top_row);
        if (idx >= 0) {
            fn = m->items[idx].fn;
            close_all();
            fn();
        } else {
            close_all();
        }
        return 1;
    }
    return 0;
}

void TopBar::draw()
{
    int i, k, x = 0, cx, top_row = visible ? 1 : 0;
    char buf[24];
    if (visible) {
        for (i = 0; i < n; i++) {                   /* opaque text: no blank-then-redraw flash */
            sprintf(buf, " %s ", menus[i]->title);
            if (menus[i]->opened) gfx_text(x, 0, buf, c_white, c_blue);
            else                  gfx_text(x, 0, buf, c_black, c_lgray);
            x += strlen(buf) * CELL_W;
        }
        gfx_fill(x, 0, SCR_W - x, CELL_H, c_lgray); /* rest of the bar */
        gfx_fill(0, CELL_H - 1, SCR_W, 1, c_dgray); /* separator line */
        for (i = 0; i < nchips; i++) {
            cx = SCR_W - 8 - (nchips - i) * CHIP_STEP + 3;
            if (chips[i]->none) {
                gfx_fill(cx, 1, CHIP, CHIP, c_white);
                for (k = 0; k < CHIP; k++) gfx_fill(cx + k, CHIP - k, 1, 1, c_red);
            } else {
                gfx_fill(cx, 1, CHIP, CHIP, chips[i]->color);
            }
            gfx_frame(cx, 1, CHIP, CHIP, c_black);
        }
    }
    for (i = 0; i < n; i++)
        if (menus[i]->opened) menus[i]->draw(top_row);
}