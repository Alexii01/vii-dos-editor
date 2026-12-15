#ifndef CLRPICK_H
#define CLRPICK_H

#include "field.h"

enum { CP_CONTINUE = 0, CP_ACCEPT = 1, CP_CANCEL = 2 };

/* index of the palette entry nearest to r,g,b; pal3 = n triples R,G,B */
int palette_nearest(const unsigned char far *pal3, int n, int r, int g, int b);

/* Generic colour dialog. Left side: a Gradient tab (saturation/brightness square plus hue bar)
   and a Swatches tab; right side: preview, R G B and hex fields and the extras.
   - thickness >= 0 shows an outline-width field (0..255); -1 hides it
   - allow_none shows a "None" button (a fill that is not painted)
   - pal3/npal > 0 puts the dialog in palette mode: the swatches are exactly these colours,
     the gradient tab and the colour fields are disabled
   on_change is called after every change, so the caller can show the colour live.
   key() and mouse() return CP_CONTINUE / CP_ACCEPT / CP_CANCEL. */
class ColorPicker {
public:
    int visible;
    int r, g, b;                        /* the chosen colour, 0..255 each */
    int none;
    int thickness;
    int dirty;                          /* something on the dialog changed; the caller clears it */
    void (*on_change)(void);

    ColorPicker();
    void show(const char *title_, int r_, int g_, int b_, int none_, int thickness_,
              int allow_none_, const unsigned char far *pal3, int npal_);
    void hide();
    int  key(int k);
    int  mouse(int x, int y, int buttons);
    void draw();

private:
    const char *title;
    int old_r, old_g, old_b, old_none;
    int has_thick, allow_none, npal, tab, hue, sat, val, focus, drag, prev_btn, sv_hue;
    const unsigned char far *pal;
    unsigned far *sv;                   /* cache of the saturation/brightness square for the current hue */
    TextField fr, fg, fb, fx, ft;
    TextField *fld[5];

    void sync_fields(int skip);
    void changed();
    void set_rgb(int nr, int ng, int nb);
    void set_hsv();
    void apply_text(int i);
    int  can_focus(int i);
    void set_focus(int i);
    void next_focus(int dir);
    int  in_field(int i, int mx, int my);
    int  swatch_count();
    void swatch_geom(int i, int *x, int *y, int *w, int *h);
    void swatch_rgb(int i, int *pr, int *pg, int *pb);
    int  click(int mx, int my);
    void drag_to(int mx, int my);
    void build_sv();
};

#endif