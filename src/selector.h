#ifndef SELECTOR_H
#define SELECTOR_H

#define SEL_MAX 64
#define SEL_VIS 12

enum { SEL_CONTINUE = 0, SEL_PICKED = 1, SEL_CANCEL = 2 };

/* generic list picker: Up/Down/PgUp/PgDn/Home/End move, Enter picks, Esc cancels.
   Used for the file list and for yes/no confirmations. */
class Selector {
public:
    char items[SEL_MAX][14];
    int count, sel, top, visible;
    Selector();
    void clear();
    int  add(const char *s);
    void show(const char *title_, const char *hint_ = "Up/Down  Enter=open  Esc");
    void hide();
    int  key(int k);
    void draw();
private:
    const char *title, *hint;
};

#endif