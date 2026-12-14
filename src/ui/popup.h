#ifndef POPUP_H
#define POPUP_H

/* generic message box. fullscreen = 1 paints over everything else (help),
   0 draws a small box on top of the UI (confirmation).
   Text that does not fit on the screen can be scrolled with scroll(). */
class Popup {
public:
    int visible;
    Popup();
    void show(const char *title_, const char **lines_, int n_, int fullscreen_);
    void hide();
    void draw();
    int  scrollable();              /* 1 when the text does not fit */
    void scroll(int delta);         /* moves the visible part; stays inside the text */
private:
    const char *title;
    const char **lines;
    int n, fullscreen, top;
    int rows_visible();
};

#endif