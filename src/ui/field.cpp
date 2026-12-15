#include <string.h>
#include "gfx.h"
#include "field.h"

TextField::TextField()
{
    buf[0] = 0; len = 0; maxlen = 3; fresh = 0; filter = 0;
}

void TextField::setup(int maxlen_, CharFilter filter_)
{
    maxlen = (maxlen_ > 11) ? 11 : maxlen_;
    filter = filter_;
}

void TextField::set(const char *s)
{
    strncpy(buf, s, maxlen);
    buf[maxlen] = 0;
    len = strlen(buf);
}

int TextField::key(int k)
{
    int c;
    if (k == 8) {                                   /* backspace */
        fresh = 0;
        if (len > 0) { buf[--len] = 0; return 1; }
        return 0;
    }
    if (k >= 32 && k < 127) {
        c = filter ? filter(k) : k;
        if (!c) return 0;
        if (fresh) { len = 0; buf[0] = 0; fresh = 0; }
        if (len < maxlen) { buf[len++] = (char)c; buf[len] = 0; return 1; }
    }
    return 0;
}

void TextField::draw(int x, int y, int w, int focused, int readonly)
{
    gfx_fill(x, y, w, 18, readonly ? c_lgray : c_white);
    gfx_frame(x, y, w, 18, focused ? c_blue : c_dgray);
    gfx_text(x + 4, y + 1, buf, readonly ? c_dgray : c_black, -1);
    if (focused && !readonly && !fresh)
        gfx_text(x + 4 + len * CELL_W, y + 1, "_", c_blue, -1);
}