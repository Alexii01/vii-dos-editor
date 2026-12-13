#ifndef UI_H
#define UI_H

extern int ui_dirty;                /* set whenever the screen has to be repainted */

int  ui_init(void);                 /* 0 = failed, image_error says why */
void ui_shutdown(void);
void ui_draw(void);
void ui_key(int key);
void ui_mouse(int x, int y, int buttons);
int  ui_quit(void);

#endif