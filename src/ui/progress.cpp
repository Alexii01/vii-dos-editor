#include <stdio.h>
#include <dos.h>
#include "dosint.h"
#include "gfx.h"
#include "progress.h"

#define BIOS_TICKS  (*(unsigned long far *)MK_FP(0x40, 0x6C))     /* 18.2 ticks per second */
#define SHOW_AFTER  3           /* ticks before the window appears */
#define REDRAW_EVERY 2          /* ticks between redraws */
#define BAR_W 240
#define BAR_H 16

Progress::Progress()
{
    title = ""; total = 1; start_tick = last_tick = 0;
    shown = 0; cancelled = 0; frame = 0;
}

void Progress::begin(const char *title_, unsigned long total_)
{
    title = title_;
    total = total_ ? total_ : 1;
    shown = 0; cancelled = 0; frame = 0;
    start_tick = last_tick = BIOS_TICKS;
}

int Progress::step(unsigned long done)
{
    unsigned long now = BIOS_TICKS;
    if (now - last_tick < REDRAW_EVERY) return !cancelled;
    last_tick = now;
    if (key_get() == 27) cancelled = 1;
    if (now - start_tick >= SHOW_AFTER) draw(done);
    return !cancelled;
}

void Progress::end()
{
    shown = 0;                  /* the caller repaints the screen */
}

void Progress::draw(unsigned long done)
{
    static const char spin[] = "|/-\\";
    int cols = 34, rows = 6;
    int left = (COLS - cols) / 2, tp = (ROWS - rows) / 2;
    int bx = (left + 2) * CELL_W, by = (tp + 2) * CELL_H;
    int filled, pct;
    char line[24];

    if (!shown) {
        gfx_window(left, tp, cols, rows, title);
        gfx_frame(bx - 1, by - 1, BAR_W + 2, BAR_H + 2, c_black);
        gfx_text(bx, (tp + 4) * CELL_H, "Esc = cancel", c_black, -1);
        shown = 1;
    }
    if (done > total) done = total;
    filled = (int)((unsigned long)BAR_W * done / total);
    pct = (int)(100UL * done / total);
    gfx_fill(bx, by, filled, BAR_H, c_blue);
    gfx_fill(bx + filled, by, BAR_W - filled, BAR_H, c_white);
    sprintf(line, "%c %3d%%     ", spin[frame & 3], pct);
    gfx_text(bx, (tp + 3) * CELL_H, line, c_black, c_lgray);
    frame++;
}