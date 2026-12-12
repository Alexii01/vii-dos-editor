#ifndef TOP_BAR_H
#define TOP_BAR_H

#include "menus.h"

/* the strip menus live in. It is optional: a drop-down opened with a key
   still appears when the bar is hidden. */
class TopBar {
public:
    int visible;
    TopBar();
    void add(Menu *m);
    void toggle(int i);
    void close_all();
    Menu *open_menu();
    int  click(int x, int y);       /* 1 = the click was used */
    void draw();
private:
    Menu *menus[4];
    int n, next_col;
};

#endif