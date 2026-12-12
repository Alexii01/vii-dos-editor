#ifndef MENUS_H
#define MENUS_H

#include "keys.h"

struct MenuItem {
    const char *label;
    const char *hint;       /* key shown on the right */
    Action fn;
};

/* generic drop-down: what it contains and what the items do is decided by the data */
class Menu {
public:
    Menu(const char *title_, MenuItem *items_, int count_);
    const char *title;
    MenuItem *items;
    int count, col, width, opened;
    void (*hook)(Menu *m, int is_open);     /* called when opened / closed */
    void open();
    void close();
    void draw(int top_row);
    int  item_at(int mx, int my, int top_row);   /* -1 = not on an item */
};

#endif