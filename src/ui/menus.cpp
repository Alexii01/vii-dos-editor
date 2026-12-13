#include <string.h>
#include "gfx.h"
#include "menus.h"

Menu::Menu(const char *title_, MenuItem *items_, int count_)
{
    int i, l, h, ml = 0, mh = 0;
    title = title_; items = items_; count = count_;
    col = 0; opened = 0; hook = 0;
    for (i = 0; i < count; i++) {
        l = strlen(items[i].label);
        h = strlen(items[i].hint);
        if (l > ml) ml = l;
        if (h > mh) mh = h;
    }
    width = ml + mh + 5;
}

void Menu::open()
{
    if (opened) return;
    opened = 1;
    if (hook) hook(this, 1);
}

void Menu::close()
{
    if (!opened) return;
    opened = 0;
    if (hook) hook(this, 0);
}

void Menu::draw(int top_row)
{
    int i, x = col * CELL_W, y = top_row * CELL_H;
    int w = width * CELL_W, h = count * CELL_H;
    gfx_fill(x, y, w, h, c_lgray);
    gfx_frame(x, y, w, h, c_black);
    for (i = 0; i < count; i++) {
        gfx_text(x + CELL_W, y + i * CELL_H, items[i].label, c_black, -1);
        gfx_text(x + w - CELL_W - (int)strlen(items[i].hint) * CELL_W,
                 y + i * CELL_H, items[i].hint, c_blue, -1);
    }
}

int Menu::item_at(int mx, int my, int top_row)
{
    int x = col * CELL_W, y = top_row * CELL_H;
    if (mx < x || mx >= x + width * CELL_W) return -1;
    if (my < y || my >= y + count * CELL_H) return -1;
    return (my - y) / CELL_H;
}