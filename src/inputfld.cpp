#include <string.h>
#include "gfx.h"
#include "inputfld.h"

InputField::InputField()
{
    buf[0] = 0; len = 0; maxlen = 8; visible = 0;
    title = ""; suffix = ""; filter = 0;
}

void InputField::show(const char *title_, const char *initial, int maxlen_,
                      const char *suffix_, CharFilter filter_)
{
    title = title_; suffix = suffix_; filter = filter_;
    maxlen = (maxlen_ > 15) ? 15 : maxlen_;
    strncpy(buf, initial, maxlen);
    buf[maxlen] = 0;
    len = strlen(buf);
    visible = 1;
}

void InputField::hide() { visible = 0; }

int InputField::key(int k)
{
    int c;
    if (k == 13) return IN_ACCEPT;
    if (k == 27) return IN_CANCEL;
    if (k == 8) {
        if (len > 0) buf[--len] = 0;
        return IN_CONTINUE;
    }
    if (k >= 32 && k < 127 && len < maxlen) {
        c = filter ? filter(k) : k;
        if (c) { buf[len++] = (char)c; buf[len] = 0; }
    }
    return IN_CONTINUE;
}

void InputField::draw()
{
    int cols = 34, rows = 5;
    int left = (COLS - cols) / 2, tp = (ROWS - rows) / 2;
    int fx = (left + 2) * CELL_W, fy = (tp + 2) * CELL_H;
    gfx_window(left, tp, cols, rows, title);
    gfx_fill(fx, fy, (maxlen + 1) * CELL_W, CELL_H, c_black);
    gfx_text(fx, fy, buf, c_white, -1);
    gfx_text(fx + len * CELL_W, fy, "_", c_yellow, -1);
    gfx_text(fx + (maxlen + 1) * CELL_W, fy, suffix, c_black, -1);
    gfx_text((left + 2) * CELL_W, (tp + 4) * CELL_H, "Enter = save   Esc = cancel", c_black, -1);
}