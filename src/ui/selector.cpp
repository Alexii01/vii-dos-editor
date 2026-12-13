#include <string.h>
#include "gfx.h"
#include "selector.h"

Selector::Selector()
{
    count = 0; sel = 0; top = 0; visible = 0; title = ""; hint = "";
}

void Selector::clear() { count = 0; sel = 0; top = 0; }

int Selector::add(const char *s)
{
    if (count >= SEL_MAX) return 0;
    strncpy(items[count], s, 13);
    items[count][13] = 0;
    count++;
    return 1;
}

void Selector::show(const char *title_, const char *hint_)
{
    title = title_;
    hint = hint_;
    visible = 1;
}

void Selector::hide() { visible = 0; }

int Selector::key(int k)
{
    if (k == 27) return SEL_CANCEL;
    if (k == 13) return count > 0 ? SEL_PICKED : SEL_CANCEL;
    if (k == 0x148) sel--;                    /* Up */
    else if (k == 0x150) sel++;               /* Down */
    else if (k == 0x149) sel -= SEL_VIS;      /* PgUp */
    else if (k == 0x151) sel += SEL_VIS;      /* PgDn */
    else if (k == 0x147) sel = 0;             /* Home */
    else if (k == 0x14F) sel = count - 1;     /* End */
    if (sel > count - 1) sel = count - 1;
    if (sel < 0) sel = 0;
    if (sel < top) top = sel;
    if (sel >= top + SEL_VIS) top = sel - SEL_VIS + 1;
    return SEL_CONTINUE;
}

void Selector::draw()
{
    int vis = (count < SEL_VIS) ? count : SEL_VIS;   /* a short list gets a short window */
    int cols = 30, rows = vis + 2;
    int left = (COLS - cols) / 2, tp = (ROWS - rows) / 2;
    int i, idx, x, y;
    gfx_window(left, tp, cols, rows, title);
    for (i = 0; i < vis; i++) {
        idx = top + i;
        if (idx >= count) break;
        x = (left + 2) * CELL_W;
        y = (tp + 1 + i) * CELL_H;
        if (idx == sel) {
            gfx_fill(left * CELL_W + 2, y, cols * CELL_W - 4, CELL_H, c_blue);
            gfx_text(x, y, items[idx], c_white, -1);
        } else {
            gfx_text(x, y, items[idx], c_black, -1);
        }
    }
    gfx_text((left + 2) * CELL_W, (tp + 1 + vis) * CELL_H, hint, c_black, -1);
}