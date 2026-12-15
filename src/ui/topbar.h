#ifndef TOPBAR_H
#define TOPBAR_H

#include "menus.h"

/* a coloured square at the right end of the bar */
struct Chip {
    unsigned color;                     /* RGB565 */
    int none;                           /* 1 = drawn crossed out (no colour) */
    void (*click)(void);
};

/* the strip menus live in. It is optional: a drop-down opened with a key
   still appears when the bar is hidden. */
class TopBar {
public:
    int visible;
    TopBar();
    void add(Menu *m);
    void add_chip(Chip *c);
    void toggle(int i);
    void close_all();
    Menu *open_menu();
    int  click(int x, int y);       /* 1 = the click was used */
    void draw();
private:
    Menu *menus[4];
    Chip *chips[4];
    int n, nchips, next_col;
};

#endif