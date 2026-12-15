#ifndef FIELD_H
#define FIELD_H

#include "inputfld.h"                   /* CharFilter */

/* a one-line text box that lives inside another component (the colour picker uses five) */
class TextField {
public:
    char buf[12];
    int len, maxlen;
    int fresh;                          /* set when the field gets the focus: the first key replaces the text */
    TextField();
    void setup(int maxlen_, CharFilter filter_);
    void set(const char *s);
    int  key(int k);                    /* 1 = the text changed */
    void draw(int x, int y, int w, int focused, int readonly);
private:
    CharFilter filter;
};

#endif