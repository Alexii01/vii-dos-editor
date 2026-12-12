#ifndef COMPONENTS_H
#define COMPONENTS_H

extern int ui_dirty;                /* set whenever the screen has to be repainted */

void ui_init(void);
void ui_shutdown(void);
void ui_draw(void);
void ui_key(int key);
void ui_mouse(int x, int y, int buttons);
int  ui_quit(void);

#endif