#ifndef POPUP_H
#define POPUP_H

/* generic message box. fullscreen = 1 paints over everything else (help),
   0 draws a small box on top of the UI (confirmation). */
class Popup {
public:
    int visible;
    Popup();
    void show(const char *title_, const char **lines_, int n_, int fullscreen_);
    void hide();
    void draw();
private:
    const char *title;
    const char **lines;
    int n, fullscreen;
};

#endif