#include <stdio.h>
#include "dosint.h"
#include "xmem.h"
#include "store.h"
#include "gfx.h"
#include "ui.h"

extern unsigned _stklen = 16384U;       /* default 4 KB stack is tight for sprintf + deep calls */

int main(void)
{
    int mx = 0, my = 0, mb = 0, lx, ly, k;

    if (!xms_init()) {
        printf("No XMS driver found.\n"
               "In dosbox.conf set xms=true under [dos] and give DOSBox\n"
               "extended memory with memsize=... under [dosbox].\n");
        return 1;
    }
    if (!mouse_init()) { printf("Mouse driver not found.\n"); return 1; }
    if (!gfx_init()) {
      printf("VESA mode 111h (640x480, 65536 colours) is not available.\n"
              "In dosbox.conf try machine=svga_s3 under [dosbox] and, if your\n"
              "DOSBox has the option, vmemsize=2 (video memory in MB).\n");
        return 1;
    }
    mouse_set_range(SCR_W - 1, SCR_H - 1);
    mouse_hide();
    if (!ui_init()) {
        gfx_close();
        printf("Cannot start: %s\n", image_error);
        return 1;
    }
    ui_draw();
    mouse_read(&mx, &my, &mb);
    cursor_draw(mx, my);
    lx = mx; ly = my;

    while (!ui_quit()) {
        k = key_get();
        if (k) ui_key(k);
        mouse_read(&mx, &my, &mb);
        ui_mouse(mx, my, mb);

        if (ui_dirty) {                         /* whole screen is repainted */
            ui_dirty = 0;
            cursor_forget();
            ui_draw();
            cursor_draw(mx, my);
            lx = mx; ly = my;
        } else if (ui_region_pending()) {       /* only the pixels around a stroke */
            cursor_erase();
            ui_draw_region();
            cursor_draw(mx, my);
            lx = mx; ly = my;
        } else if (mx != lx || my != ly) {      /* only the cursor moved */
            cursor_erase();
            cursor_draw(mx, my);
            lx = mx; ly = my;
        }
    }
    ui_shutdown();
    gfx_close();
    return 0;
}