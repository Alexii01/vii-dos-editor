#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <alloc.h>
#include "gfx.h"
#include "clrpick.h"

/* ---------- layout: pixels relative to the window, which is centred on the screen ---------- */
#define W_COLS  56
#define W_ROWS  21
#define W_COL0  ((COLS - W_COLS) / 2)
#define W_ROW0  ((ROWS - W_ROWS) / 2)
#define WX      (W_COL0 * CELL_W)
#define WY      (W_ROW0 * CELL_H)
#define AX(v)   (WX + (v))
#define AY(v)   (WY + (v))

#define TAB_Y   24
#define TAB_W   96
#define TAB_H   20
#define PAN_X   12
#define PAN_Y   48
#define PAN_W   224
#define PAN_H   224
#define SV_X    (PAN_X + 8)
#define SV_Y    (PAN_Y + 8)
#define SV_N    160
#define HUE_X   (SV_X + SV_N + 12)
#define HUE_W   24
#define SW      13                      /* swatch cell */
#define RX      252
#define FLD_X   (RX + 64)
#define ROW_R   104
#define ROW_G   128
#define ROW_B   152
#define ROW_X   176
#define ROW_T   200
#define NONE_Y  228
#define BTN_Y   300

static int last_tab = 0;                /* the dialog opens on the tab used last */

static const int field_y[5] = { ROW_R, ROW_G, ROW_B, ROW_X, ROW_T };
static const int field_w[5] = { 40, 40, 40, 64, 40 };

/* ---------- colour arithmetic (hue 0..1535, saturation and value 0..255) ---------- */

static void hsv2rgb(int h, int s, int v, int *r, int *g, int *b)
{
    int sector = h / 256, f = h % 256, p, q, t;
    if (s == 0) { *r = *g = *b = v; return; }
    p = (int)((long)v * (255 - s) / 255);
    q = (int)((long)v * (255 - (long)s * f / 255) / 255);
    t = (int)((long)v * (255 - (long)s * (255 - f) / 255) / 255);
    switch (sector) {
    case 0:  *r = v; *g = t; *b = p; break;
    case 1:  *r = q; *g = v; *b = p; break;
    case 2:  *r = p; *g = v; *b = t; break;
    case 3:  *r = p; *g = q; *b = v; break;
    case 4:  *r = t; *g = p; *b = v; break;
    default: *r = v; *g = p; *b = q; break;
    }
}

/* the hue is left alone for greys, so dragging through grey does not make it jump */
static void rgb2hsv(int r, int g, int b, int *h, int *s, int *v)
{
    int mx = (r > g) ? ((r > b) ? r : b) : ((g > b) ? g : b);
    int mn = (r < g) ? ((r < b) ? r : b) : ((g < b) ? g : b);
    int d = mx - mn, hh;
    *v = mx;
    *s = mx ? (int)((long)d * 255 / mx) : 0;
    if (d == 0) return;
    if (mx == r)      hh = (int)((long)(g - b) * 256 / d);
    else if (mx == g) hh = 512 + (int)((long)(b - r) * 256 / d);
    else              hh = 1024 + (int)((long)(r - g) * 256 / d);
    if (hh < 0) hh += 1536;
    if (hh >= 1536) hh -= 1536;
    *h = hh;
}

static int hexval(int c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return 0;
}

static int digit_filter(int ch) { return (ch >= '0' && ch <= '9') ? ch : 0; }

static int hex_filter(int ch)
{
    if (ch >= 'a' && ch <= 'f') return ch - 32;
    if ((ch >= '0' && ch <= '9') || (ch >= 'A' && ch <= 'F')) return ch;
    return 0;
}

int palette_nearest(const unsigned char far *pal3, int n, int r, int g, int b)
{
    int i, best = 0;
    long bd = 0x7FFFFFFFL, d, dr, dg, db;
    for (i = 0; i < n; i++) {
        dr = (int)pal3[i * 3] - r;
        dg = (int)pal3[i * 3 + 1] - g;
        db = (int)pal3[i * 3 + 2] - b;
        d = dr * dr + dg * dg + db * db;
        if (d < bd) { bd = d; best = i; }
    }
    return best;
}

/* ---------- construction ---------- */

ColorPicker::ColorPicker()
{
    visible = 0; r = g = b = 0; none = 0; thickness = 0; dirty = 0; on_change = 0;
    title = ""; old_r = old_g = old_b = 0; old_none = 0;
    has_thick = 0; allow_none = 0; npal = 0; pal = 0;
    tab = 0; hue = 0; sat = 0; val = 0; focus = -1; drag = 0; prev_btn = 0;
    sv = 0; sv_hue = -1;
    fr.setup(3, digit_filter); fg.setup(3, digit_filter); fb.setup(3, digit_filter);
    fx.setup(6, hex_filter);   ft.setup(3, digit_filter);
    fld[0] = &fr; fld[1] = &fg; fld[2] = &fb; fld[3] = &fx; fld[4] = &ft;
}

void ColorPicker::show(const char *title_, int r_, int g_, int b_, int none_, int thickness_,
                       int allow_none_, const unsigned char far *pal3, int npal_)
{
    title = title_;
    r = r_; g = g_; b = b_; none = none_;
    old_r = r; old_g = g; old_b = b; old_none = none;
    has_thick = (thickness_ >= 0);
    thickness = has_thick ? thickness_ : 0;
    allow_none = allow_none_;
    pal = pal3; npal = npal_;
    tab = (npal > 0) ? 1 : last_tab;
    focus = -1; drag = 0; prev_btn = 1; sv_hue = -1;
    if (!sv) sv = (unsigned far *)farmalloc((unsigned long)SV_N * SV_N * 2);
    rgb2hsv(r, g, b, &hue, &sat, &val);
    sync_fields(-1);
    visible = 1;
    dirty = 1;
}

void ColorPicker::hide()
{
    visible = 0;
}

/* ---------- state changes ---------- */

void ColorPicker::sync_fields(int skip)
{
    char t[12];
    if (skip != 0) { sprintf(t, "%d", r); fr.set(t); }
    if (skip != 1) { sprintf(t, "%d", g); fg.set(t); }
    if (skip != 2) { sprintf(t, "%d", b); fb.set(t); }
    if (skip != 3) { sprintf(t, "%02X%02X%02X", r, g, b); fx.set(t); }
    if (skip != 4) { sprintf(t, "%d", thickness); ft.set(t); }
}

void ColorPicker::changed()
{
    dirty = 1;
    if (on_change) on_change();
}

void ColorPicker::set_rgb(int nr, int ng, int nb)
{
    r = nr; g = ng; b = nb;
    none = 0;
    rgb2hsv(r, g, b, &hue, &sat, &val);
    sync_fields(-1);
    changed();
}

void ColorPicker::set_hsv()
{
    hsv2rgb(hue, sat, val, &r, &g, &b);
    none = 0;
    sync_fields(-1);
    changed();
}

/* the text of field i was edited: take its value over and refresh the other fields */
void ColorPicker::apply_text(int i)
{
    int v;
    if (i <= 2) {
        v = atoi(fld[i]->buf);
        if (v > 255) v = 255;
        if (i == 0) r = v; else if (i == 1) g = v; else b = v;
        none = 0;
        rgb2hsv(r, g, b, &hue, &sat, &val);
        sync_fields(i);
        changed();
    } else if (i == 3) {
        if (fx.len == 6) {
            r = hexval(fx.buf[0]) * 16 + hexval(fx.buf[1]);
            g = hexval(fx.buf[2]) * 16 + hexval(fx.buf[3]);
            b = hexval(fx.buf[4]) * 16 + hexval(fx.buf[5]);
            none = 0;
            rgb2hsv(r, g, b, &hue, &sat, &val);
            sync_fields(3);
            changed();
        }
    } else {
        v = atoi(ft.buf);
        if (v > 255) v = 255;
        thickness = v;
        changed();
    }
}

/* ---------- focus ---------- */

int ColorPicker::can_focus(int i)
{
    if (i == 4) return has_thick;
    return npal == 0;                   /* in palette mode the colour fields only display */
}

void ColorPicker::set_focus(int i)
{
    if (focus >= 0 && focus != i) sync_fields(-1);      /* tidy up the text of the field being left */
    focus = i;
    if (i >= 0) fld[i]->fresh = 1;
    dirty = 1;
}

void ColorPicker::next_focus(int dir)
{
    int i = focus, k;
    if (focus < 0) i = (dir > 0) ? -1 : 5;
    for (k = 0; k < 5; k++) {
        i += dir;
        if (i < 0) i = 4;
        if (i > 4) i = 0;
        if (can_focus(i)) { set_focus(i); return; }
    }
    set_focus(-1);
}

int ColorPicker::in_field(int i, int mx, int my)
{
    return mx >= FLD_X && mx < FLD_X + field_w[i] && my >= field_y[i] && my < field_y[i] + 18;
}

/* ---------- swatches ---------- */

int ColorPicker::swatch_count()
{
    return (npal > 0) ? npal : 16 + 16 + 24 * 8;
}

/* palette mode: a 16 x 16 grid. Otherwise: 16 basic colours, 16 greys, then 24 hues x 8 shades */
void ColorPicker::swatch_geom(int i, int *x, int *y, int *w, int *h)
{
    if (npal > 0 || i < 32) {
        *x = PAN_X + 8 + (i % 16) * SW;
        *y = PAN_Y + 8 + (i / 16) * SW;
        *w = SW; *h = SW;
        return;
    }
    i -= 32;
    *x = PAN_X + 8 + (i % 24) * 8;
    *y = PAN_Y + 8 + 2 * SW + 6 + (i / 24) * SW;
    *w = 8; *h = SW;
}

void ColorPicker::swatch_rgb(int i, int *pr, int *pg, int *pb)
{
    static const unsigned char basic[16][3] = {
        {0,0,0}, {0,0,170}, {0,170,0}, {0,170,170}, {170,0,0}, {170,0,170}, {170,85,0}, {170,170,170},
        {85,85,85}, {85,85,255}, {85,255,85}, {85,255,255}, {255,85,85}, {255,85,255}, {255,255,85}, {255,255,255}
    };
    static const int shade_s[8] = { 80, 150, 255, 255, 255, 255, 255, 255 };
    static const int shade_v[8] = { 255, 255, 255, 200, 150, 100, 60, 30 };
    int row;
    if (npal > 0) {
        *pr = pal[i * 3]; *pg = pal[i * 3 + 1]; *pb = pal[i * 3 + 2];
    } else if (i < 16) {
        *pr = basic[i][0]; *pg = basic[i][1]; *pb = basic[i][2];
    } else if (i < 32) {
        *pr = *pg = *pb = (i - 16) * 17;
    } else {
        i -= 32;
        row = i / 24;
        hsv2rgb((i % 24) * 64, shade_s[row], shade_v[row], pr, pg, pb);
    }
}

/* ---------- gradient ---------- */

void ColorPicker::build_sv()
{
    static int c0r[SV_N], c0g[SV_N], c0b[SV_N];
    int x, y, br, bg, bb, s, v;
    unsigned mult;
    unsigned far *p;

    if (!sv || sv_hue == hue) return;
    hsv2rgb(hue, 255, 255, &br, &bg, &bb);
    for (x = 0; x < SV_N; x++) {                    /* colour at full brightness, for every saturation */
        s = (int)((long)x * 255 / (SV_N - 1));
        c0r[x] = 255 - s + (int)((long)s * br / 255);
        c0g[x] = 255 - s + (int)((long)s * bg / 255);
        c0b[x] = 255 - s + (int)((long)s * bb / 255);
    }
    for (y = 0; y < SV_N; y++) {
        v = 255 - (int)((long)y * 255 / (SV_N - 1));
        mult = (unsigned)v + 1;
        p = sv + (unsigned)y * SV_N;
        for (x = 0; x < SV_N; x++)
            p[x] = rgb565((int)(((unsigned)c0r[x] * mult) >> 8),
                          (int)(((unsigned)c0g[x] * mult) >> 8),
                          (int)(((unsigned)c0b[x] * mult) >> 8));
    }
    sv_hue = hue;
}

void ColorPicker::drag_to(int mx, int my)
{
    int s, v, h;
    if (drag == 1) {
        s = (int)((long)(mx - SV_X) * 255 / (SV_N - 1));
        v = 255 - (int)((long)(my - SV_Y) * 255 / (SV_N - 1));
        if (s < 0) s = 0;
        if (s > 255) s = 255;
        if (v < 0) v = 0;
        if (v > 255) v = 255;
        if (s != sat || v != val) { sat = s; val = v; set_hsv(); }
    } else if (drag == 2) {
        h = (int)((long)(my - SV_Y) * 1536 / SV_N);
        if (h < 0) h = 0;
        if (h > 1535) h = 1535;
        if (h != hue) { hue = h; set_hsv(); }
    }
}

/* ---------- input ---------- */

int ColorPicker::click(int mx, int my)
{
    int i, x, y, w, h, nr, ng, nb;

    if (my >= TAB_Y && my < TAB_Y + TAB_H) {                    /* tabs */
        if (mx >= PAN_X && mx < PAN_X + TAB_W) {
            if (npal == 0) { tab = 0; last_tab = 0; dirty = 1; }
            return CP_CONTINUE;
        }
        if (mx >= PAN_X + TAB_W + 4 && mx < PAN_X + 2 * TAB_W + 4) {
            tab = 1; last_tab = 1; dirty = 1;
            return CP_CONTINUE;
        }
    }
    if (my >= BTN_Y && my < BTN_Y + 22) {                       /* OK, Cancel */
        if (mx >= RX && mx < RX + 80) return CP_ACCEPT;
        if (mx >= RX + 96 && mx < RX + 176) return CP_CANCEL;
    }
    if (allow_none && mx >= RX && mx < RX + 80 && my >= NONE_Y && my < NONE_Y + 20) {
        none = !none;
        changed();
        return CP_CONTINUE;
    }
    for (i = 0; i < 5; i++)                                     /* fields */
        if (can_focus(i) && in_field(i, mx, my)) { set_focus(i); return CP_CONTINUE; }

    if (tab == 1) {
        for (i = 0; i < swatch_count(); i++) {
            swatch_geom(i, &x, &y, &w, &h);
            if (mx >= x && mx < x + w && my >= y && my < y + h) {
                swatch_rgb(i, &nr, &ng, &nb);
                set_rgb(nr, ng, nb);
                return CP_CONTINUE;
            }
        }
    } else {
        if (mx >= SV_X && mx < SV_X + SV_N && my >= SV_Y && my < SV_Y + SV_N) {
            drag = 1; drag_to(mx, my);
        } else if (mx >= HUE_X && mx < HUE_X + HUE_W && my >= SV_Y && my < SV_Y + SV_N) {
            drag = 2; drag_to(mx, my);
        }
    }
    return CP_CONTINUE;
}

int ColorPicker::mouse(int x, int y, int buttons)
{
    int left = buttons & 1, mx = x - WX, my = y - WY, res = CP_CONTINUE;
    if (left && !(prev_btn & 1)) res = click(mx, my);
    else if (left && drag) drag_to(mx, my);
    if (!left) drag = 0;
    prev_btn = buttons;
    return res;
}

int ColorPicker::key(int k)
{
    if (k == 27) return CP_CANCEL;
    if (k == 13) return CP_ACCEPT;
    if (k == 9)     { next_focus(1);  return CP_CONTINUE; }     /* Tab */
    if (k == 0x10F) { next_focus(-1); return CP_CONTINUE; }     /* Shift+Tab */
    if (k == 0x149 || k == 0x151) {                             /* PgUp / PgDn: the other tab */
        if (npal == 0) { tab = !tab; last_tab = tab; dirty = 1; }
        return CP_CONTINUE;
    }
    if (focus >= 0 && fld[focus]->key(k)) apply_text(focus);
    dirty = 1;
    return CP_CONTINUE;
}

/* ---------- drawing ---------- */

static void draw_box(int x, int y, int w, int h, int r, int g, int b, int none)
{
    int k;
    if (none) {
        gfx_fill(x, y, w, h, c_white);
        for (k = 0; k < h; k++) gfx_fill(x + (long)k * (w - 1) / (h - 1), y + h - 1 - k, 1, 1, c_red);
    } else {
        gfx_fill(x, y, w, h, rgb565(r, g, b));
    }
    gfx_frame(x, y, w, h, c_black);
}

void ColorPicker::draw()
{
    static const char *label[5] = { "R", "G", "B", "Hex #", "Width" };
    int i, x, y, w, h, n, sx, sy, pr, pg, pb;
    long hy;

    gfx_window(W_COL0, W_ROW0, W_COLS, W_ROWS, title);

    for (i = 0; i < 2; i++) {                                           /* tabs */
        x = AX(PAN_X + i * (TAB_W + 4)); y = AY(TAB_Y);
        gfx_fill(x, y, TAB_W, TAB_H, (i == tab) ? c_white : c_lgray);
        gfx_frame(x, y, TAB_W, TAB_H, c_black);
        gfx_text(x + 12, y + 2, i == 0 ? "Gradient" : "Swatches",
                 (i == 0 && npal > 0) ? c_dgray : c_black, -1);
    }
    gfx_fill(AX(PAN_X), AY(PAN_Y), PAN_W, PAN_H, c_dgray);
    gfx_frame(AX(PAN_X), AY(PAN_Y), PAN_W, PAN_H, c_black);

    if (tab == 1) {
        n = swatch_count();
        for (i = 0; i < n; i++) {
            swatch_geom(i, &x, &y, &w, &h);
            swatch_rgb(i, &pr, &pg, &pb);
            gfx_fill(AX(x), AY(y), w, h, rgb565(pr, pg, pb));
        }
        if (!none)
            for (i = 0; i < n; i++) {                                   /* mark the current colour */
                swatch_rgb(i, &pr, &pg, &pb);
                if (pr == r && pg == g && pb == b) {
                    swatch_geom(i, &x, &y, &w, &h);
                    gfx_frame(AX(x) - 1, AY(y) - 1, w + 2, h + 2, c_black);
                    gfx_frame(AX(x), AY(y), w, h, c_white);
                    break;
                }
            }
    } else if (!sv) {
        gfx_text(AX(PAN_X + 8), AY(PAN_Y + 8), "Not enough memory", c_white, -1);
    } else {
        build_sv();
        for (y = 0; y < SV_N; y++)
            gfx_putline(AX(SV_X), AY(SV_Y + y), sv + (unsigned)y * SV_N, SV_N);
        gfx_frame(AX(SV_X) - 1, AY(SV_Y) - 1, SV_N + 2, SV_N + 2, c_black);
        for (y = 0; y < SV_N; y++) {                                    /* hue bar */
            hsv2rgb((int)((long)y * 1536 / SV_N), 255, 255, &pr, &pg, &pb);
            gfx_fill(AX(HUE_X), AY(SV_Y + y), HUE_W, 1, rgb565(pr, pg, pb));
        }
        gfx_frame(AX(HUE_X) - 1, AY(SV_Y) - 1, HUE_W + 2, SV_N + 2, c_black);
        sx = SV_X + (int)((long)sat * (SV_N - 1) / 255);                /* markers */
        sy = SV_Y + (int)((long)(255 - val) * (SV_N - 1) / 255);
        gfx_frame(AX(sx) - 4, AY(sy) - 4, 9, 9, c_black);
        gfx_frame(AX(sx) - 3, AY(sy) - 3, 7, 7, c_white);
        hy = SV_Y + (long)hue * SV_N / 1536;
        gfx_frame(AX(HUE_X) - 2, AY((int)hy) - 2, HUE_W + 4, 5, c_black);
        gfx_frame(AX(HUE_X) - 1, AY((int)hy) - 1, HUE_W + 2, 3, c_white);
    }
    if (npal > 0) {
        gfx_text(AX(PAN_X), AY(BTN_Y), "Palette image: pick one", c_black, -1);
        gfx_text(AX(PAN_X), AY(BTN_Y + 16), "of its own colours", c_black, -1);
    }

    draw_box(AX(RX), AY(48), 84, 32, r, g, b, none);                    /* new and old colour */
    draw_box(AX(RX + 92), AY(48), 84, 32, old_r, old_g, old_b, old_none);
    gfx_text(AX(RX + 28), AY(82), "New", c_black, -1);
    gfx_text(AX(RX + 124), AY(82), "Old", c_black, -1);

    for (i = 0; i < 5; i++) {                                           /* fields */
        if (i == 4 && !has_thick) continue;
        gfx_text(AX(RX), AY(field_y[i]) + 1, label[i], c_black, -1);
        fld[i]->draw(AX(FLD_X), AY(field_y[i]), field_w[i], focus == i, !can_focus(i));
    }
    if (allow_none) {
        gfx_fill(AX(RX), AY(NONE_Y), 80, 20, none ? c_blue : c_lgray);
        gfx_frame(AX(RX), AY(NONE_Y), 80, 20, c_black);
        gfx_text(AX(RX + 20), AY(NONE_Y) + 2, "None", none ? c_white : c_black, -1);
    }
    gfx_fill(AX(RX), AY(BTN_Y), 80, 22, c_lgray);                       /* buttons */
    gfx_frame(AX(RX), AY(BTN_Y), 80, 22, c_black);
    gfx_text(AX(RX + 32), AY(BTN_Y) + 3, "OK", c_black, -1);
    gfx_fill(AX(RX + 96), AY(BTN_Y), 80, 22, c_lgray);
    gfx_frame(AX(RX + 96), AY(BTN_Y), 80, 22, c_black);
    gfx_text(AX(RX + 112), AY(BTN_Y) + 3, "Cancel", c_black, -1);
}