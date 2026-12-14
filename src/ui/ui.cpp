/* ui.cpp - glue: the generic components get their data and behaviour here. */
#include <stdio.h>
#include <string.h>
#include <dir.h>
#include "xmem.h"
#include "gfx.h"
#include "store.h"
#include "bitmap.h"
#include "indexed.h"
#include "fx.h"
#include "import.h"
#include "keys.h"
#include "menus.h"
#include "topbar.h"
#include "popup.h"
#include "selector.h"
#include "inputfld.h"
#include "progress.h"
#include "ppmout.h"
#include "ui.h"

#define PAN_STEP     32
#define BRIGHT_STEP  16
#define STATUS_Y     (SCR_H - CELL_H)
#define NEW_W        300
#define NEW_H        300
#define EXPORT_NATIVE 0
#define EXPORT_PPM    1

int ui_dirty = 1;

/* ---------- state ---------- */
static Bitmap *img = 0;
static Undo undo;
static int  zoom = 0;                               /* -10..10, 0 = 1:1 */
static long offx = 0, offy = 0;                     /* view offset in screen pixels */
static int sel_mode = 0, has_sel = 0;
static int sel_x0, sel_y0, sel_x1, sel_y1;          /* selection in image coordinates */
static int dragging = 0, anch_x, anch_y, press_x, press_y, prev_btn = 0;
static int quit_flag = 0;
static char status[64] = "";
static char pending_path[16];
static int export_kind = EXPORT_NATIVE;

static ShortcutTable keys;
static TopBar topbar;
static Popup help, confirm;
static Selector selector;
static InputField input;
static Progress progress;

/* ---------- actions (declared first: the menus point at them) ---------- */
static void act_menu_file(void);     static void act_menu_tools(void);
static void act_import(void);        static void act_export(void);
static void act_exit(void);          static void act_selection(void);
static void act_select_all(void);    static void act_bright_up(void);
static void act_bright_down(void);   static void act_contrast_up(void);
static void act_contrast_down(void); static void act_invert(void);
static void act_pan_left(void);      static void act_pan_right(void);
static void act_pan_up(void);        static void act_pan_down(void);
static void act_zoom_in(void);       static void act_zoom_out(void);
static void act_original(void);      static void act_help(void);
static void act_undo(void);          static void act_toggle_bar(void);
static void act_escape(void);        static void act_rotate_left(void);
static void act_rotate_right(void);  static void act_reload(void);
static void act_export_ppm(void);

static MenuItem file_items[] = {
    { "Import",     "m", act_import },
    { "Export",     ",", act_export },
    { "Export PPM", "p", act_export_ppm },
    { "Exit",       "q", act_exit }
};
static MenuItem tools_items[] = {
    { "Selection",          "g", act_selection },
    { "Select whole image", "G", act_select_all },
    { "Brightness up",      "u", act_bright_up },
    { "Brightness down",    "U", act_bright_down },
    { "Contrast up",        "i", act_contrast_up },
    { "Contrast down",      "I", act_contrast_down },
    { "Invert",             "o", act_invert }
};
static Menu file_menu("File", file_items, 3);
static Menu tools_menu("Tools", tools_items, 7);

static const char *help_lines[] = {
    "Menus:   .  File      t  Tools",
    "In File: m Import  , Export  p Export PPM  q Exit",
    "",
    "Selection:  g  mode on/off (drag with the mouse)",
    "            G  select whole image",
    "            Esc  clear selection",
    "",
    "Effects (selection, or whole image if none):",
    "  u / U  brightness up / down",
    "  i / I  contrast up / down",
    "  o      invert",
    "",
    "View:  h j k l  pan left / down / up / right",
    "       d / s    zoom in / out",
    "       a        original size (1:1)",
    "       w / e    rotate left / right",
    "",
    "r  undo last change      ]  show / hide top bar",
    "R  reload from disk      /  this help",
    "(any key or click closes the help)"
};
static const char *confirm_lines[] = { "File exists. Overwrite? (y/n)" };

/* ---------- helpers ---------- */

static void set_status(const char *s)
{
    strncpy(status, s, 63);
    status[63] = 0;
    ui_dirty = 1;
}

static void begin_action(void)          /* every action closes open drop-downs first */
{
    topbar.close_all();
    ui_dirty = 1;
}

/* ---------- view ---------- */

static int zfactor(void) { return zoom >= 0 ? zoom + 1 : 1 - zoom; }

static long scaled(int n)
{
    int f = zfactor();
    return zoom >= 0 ? (long)n * f : ((long)n + f - 1) / f;
}

static int vp_top(void) { return topbar.visible ? CELL_H : 0; }
static int vp_h(void)   { return STATUS_Y - vp_top(); }

static void view_clamp(void)
{
    long sw = scaled(img->w), sh = scaled(img->h);
    if (sw <= SCR_W) offx = 0;
    else { if (offx < 0) offx = 0; if (offx > sw - SCR_W) offx = sw - SCR_W; }
    if (sh <= vp_h()) offy = 0;
    else { if (offy < 0) offy = 0; if (offy > sh - vp_h()) offy = sh - vp_h(); }
}

/* screen position of the image's top-left corner (the image is centred when it is small) */
static void view_origin(long *ox, long *oy)
{
    long sw = scaled(img->w), sh = scaled(img->h);
    *ox = (sw <= SCR_W) ? (SCR_W - sw) / 2 : -offx;
    *oy = vp_top() + ((sh <= vp_h()) ? (vp_h() - sh) / 2 : -offy);
}

/* screen -> image pixel, clamped to the image (so a drag may leave it) */
static void screen_to_image(int sx, int sy, int *ix, int *iy)
{
    long ox, oy, dx, dy;
    int f = zfactor();
    view_origin(&ox, &oy);
    dx = sx - ox; dy = sy - oy;
    if (dx < 0) dx = 0;
    if (dy < 0) dy = 0;
    if (zoom >= 0) { dx /= f; dy /= f; }
    else           { dx *= f; dy *= f; }
    if (dx > img->w - 1) dx = img->w - 1;
    if (dy > img->h - 1) dy = img->h - 1;
    *ix = (int)dx;
    *iy = (int)dy;
}

static void do_zoom(int delta)
{
    int nz = zoom + delta, icx, icy, f;
    if (nz < -10 || nz > 10) return;
    screen_to_image(SCR_W / 2, vp_top() + vp_h() / 2, &icx, &icy);   /* keep the centre */
    zoom = nz;
    f = zfactor();
    if (zoom >= 0) { offx = (long)icx * f - SCR_W / 2; offy = (long)icy * f - vp_h() / 2; }
    else           { offx = icx / f - SCR_W / 2;       offy = icy / f - vp_h() / 2; }
    view_clamp();
}

/* ---------- drawing ---------- */

static unsigned cbuf[SCR_W + 2];        /* one screen row, RGB565 */
static unsigned srcbuf[330];            /* source pixels of one row when zoomed in (at most 322) */

static void draw_canvas(void)
{
    int top = vp_top(), vh = vp_h(), f = zfactor();
    long ox, oy, sw, sh, rel;
    int x0, x1, y0, y1, sy, n, k, iy, last_iy = -1, first, count, ix, rep;

    view_origin(&ox, &oy);
    sw = scaled(img->w); sh = scaled(img->h);
    x0 = (ox < 0) ? 0 : (int)ox;
    x1 = (ox + sw > SCR_W) ? SCR_W : (int)(ox + sw);
    y0 = (oy < top) ? top : (int)oy;
    y1 = (oy + sh > top + vh) ? top + vh : (int)(oy + sh);
    n = x1 - x0;

    /* background only where the image does not cover it: no full prefill, no flicker */
    if (n <= 0 || y1 <= y0) { gfx_fill(0, top, SCR_W, vh, c_dgray); return; }
    gfx_fill(0, top, SCR_W, y0 - top, c_dgray);             /* above */
    gfx_fill(0, y1, SCR_W, top + vh - y1, c_dgray);         /* below */
    gfx_fill(0, y0, x0, y1 - y0, c_dgray);                  /* left  */
    gfx_fill(x1, y0, SCR_W - x1, y1 - y0, c_dgray);         /* right */

    for (sy = y0; sy < y1; sy++) {
        iy = (zoom >= 0) ? (int)((sy - oy) / f) : (int)((sy - oy) * f);
        if (iy != last_iy) {                        /* rows of one zoomed pixel are identical */
            last_iy = iy;
            rel = x0 - ox;                          /* first visible column, in screen units */
            if (zoom == 0) {
                img->read_row((int)rel, iy, n, 1, cbuf);
            } else if (zoom > 0) {
                first = (int)(rel / f);
                count = (int)((rel + n - 1) / f) - first + 1;
                img->read_row(first, iy, count, 1, srcbuf);
                ix = 0;
                rep = f - (int)(rel % f);
                for (k = 0; k < n; k++) {
                    cbuf[k] = srcbuf[ix];
                    if (--rep == 0) { ix++; rep = f; }
                }
            } else {
                img->read_row((int)(rel * f), iy, n, f, cbuf);      /* every f-th pixel */
            }
        }
        gfx_putline(x0, sy, cbuf, n);
    }
}

/* frame edges are clipped to the viewport (coordinates can be far outside the screen) */
static void edge_h(long y, long xa, long xb, unsigned color)
{
    if (y < vp_top() || y >= vp_top() + vp_h()) return;
    if (xa < 0) xa = 0;
    if (xb > SCR_W) xb = SCR_W;
    if (xb > xa) gfx_fill((int)xa, (int)y, (int)(xb - xa), 1, color);
}

static void edge_v(long x, long ya, long yb, unsigned color)
{
    if (x < 0 || x >= SCR_W) return;
    if (ya < vp_top()) ya = vp_top();
    if (yb > vp_top() + vp_h()) yb = vp_top() + vp_h();
    if (yb > ya) gfx_fill((int)x, (int)ya, 1, (int)(yb - ya), color);
}

static void rect_frame(long a, long b, long c, long d, unsigned color)
{
    edge_h(b, a, c, color);
    edge_h(d - 1, a, c, color);
    edge_v(a, b, d, color);
    edge_v(c - 1, b, d, color);
}

static void draw_selection(void)
{
    long ox, oy, a, b, c, d;
    int f = zfactor();
    if (!has_sel) return;
    view_origin(&ox, &oy);
    if (zoom >= 0) {
        a = ox + (long)sel_x0 * f;         b = oy + (long)sel_y0 * f;
        c = ox + (long)(sel_x1 + 1) * f;   d = oy + (long)(sel_y1 + 1) * f;
    } else {
        a = ox + sel_x0 / f;               b = oy + sel_y0 / f;
        c = ox + sel_x1 / f + 1;           d = oy + sel_y1 / f + 1;
    }
    rect_frame(a, b, c, d, c_yellow);
    if (c - a > 2 && d - b > 2) rect_frame(a + 1, b + 1, c - 1, d - 1, c_black);
}

static void draw_status(void)
{
    char buf[200], zs[10], ss[40];
    int l;
    if (zoom == 0) strcpy(zs, "1:1");
    else if (zoom > 0) sprintf(zs, "x%d", zoom + 1);
    else sprintf(zs, "1/%d", 1 - zoom);
    if (has_sel) sprintf(ss, "sel %d,%d-%d,%d", sel_x0, sel_y0, sel_x1, sel_y1);
    else strcpy(ss, "no selection");
    sprintf(buf, " %s%s %dx%d | %s | %s%s | %s", img->name, img->ext(), img->w, img->h, zs, ss,
            sel_mode ? " [SELECT]" : "", status);
    l = strlen(buf);
    while (l < COLS) buf[l++] = ' ';                /* pad: opaque text replaces the old fill */
    buf[l] = 0;
    gfx_text(0, STATUS_Y, buf, c_black, c_lgray);
}

void ui_draw(void)
{
    if (help.visible) { help.draw(); return; }      /* replaces every other element */
    draw_canvas();
    draw_selection();
    topbar.draw();
    draw_status();
    if (selector.visible) selector.draw();
    if (input.visible) input.draw();
    if (confirm.visible) confirm.draw();
}

/* ---------- bitmaps ---------- */

static Bitmap *make_blank(void)
{
    Indexed *b = new Indexed;
    if (!b) { image_error = "Not enough memory"; return 0; }
    if (!b->create(NEW_W, NEW_H)) { delete b; return 0; }
    return b;
}

static void install_image_state(void)
{
    zoom = 0; offx = offy = 0;
    has_sel = 0; dragging = 0;
    undo_clear(undo);
    img->prepare_display();
    view_clamp();
    ui_dirty = 1;
}

static void replace_image(Bitmap *nb, const char *msg)
{
    delete img;
    img = nb;
    install_image_state();
    set_status(msg);
}

/* ---------- modal dialogs (all keys are captured while they are open) ---------- */

static void close_modal(void)
{
    keys.clear_capture();
    selector.hide(); input.hide(); confirm.hide();
    ui_dirty = 1;
}

static void cap_selector(int k)
{
    int r = selector.key(k);
    char name[14];
    Bitmap *nb;
    ui_dirty = 1;
    if (r == SEL_CONTINUE) return;
    strcpy(name, selector.items[selector.sel]);
    close_modal();
    if (r != SEL_PICKED) return;
    nb = import_file(name, &progress);
    if (nb) replace_image(nb, "Loaded");
    else    set_status(image_error);
}

static void do_save(const char *path)
{
    char msg[40];
    int ok;
    if (export_kind == EXPORT_PPM) {
        ok = export_ppm(*img, path, &progress);     /* a one-off export: the image keeps its name */
    } else {
        ok = img->save(path, &progress);
        if (ok) img->set_file(path);                /* later exports default to this name */
    }
    if (ok) {
        sprintf(msg, "Saved %s", path);
        set_status(msg);
    } else {
        set_status(image_error);
    }
    ui_dirty = 1;
}

static void cap_confirm(int k)
{
    close_modal();
    if (k == 'y' || k == 'Y') do_save(pending_path);
    else set_status("Export cancelled");
}

static int name_filter(int ch)      /* letters, digits, _ and - ; a dot is impossible */
{
    if (ch >= 'a' && ch <= 'z') return ch - 32;
    if ((ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '_' || ch == '-') return ch;
    return 0;
}

static void cap_input(int k)
{
    int r = input.key(k);
    FILE *t;
    ui_dirty = 1;
    if (r == IN_CONTINUE) return;
    if (r == IN_ACCEPT && input.len == 0) { set_status("Enter a name"); return; }
    if (r == IN_CANCEL) { close_modal(); return; }
    sprintf(pending_path, "%s%s", input.buf, export_kind == EXPORT_PPM ? ".PPM" : img->ext());
    close_modal();
    t = fopen(pending_path, "rb");
    if (t) {                                        /* exists: ask first */
        fclose(t);
        confirm.show("Export", confirm_lines, 1, 0);
        keys.set_capture(cap_confirm);
    } else {
        do_save(pending_path);
    }
}

static void do_reload(void)
{
    Bitmap *nb;
    int was_new = img->is_new;
    undo_clear(undo);                       /* frees memory before the file is loaded */
    if (was_new) nb = make_blank();         /* nothing on disk: back to a blank canvas */
    else         nb = import_file(img->file, &progress);
    if (nb) replace_image(nb, was_new ? "Canvas reset" : "Reloaded");
    else    set_status(image_error);        /* the current image stays */
}

static void cap_reload(int k)
{
    int r = selector.key(k), choice = selector.sel;
    ui_dirty = 1;
    if (r == SEL_CONTINUE) return;
    close_modal();
    if (r == SEL_PICKED && choice == 1) do_reload();
}

/* ---------- action implementations ---------- */

static void act_menu_file(void)  { topbar.toggle(0); ui_dirty = 1; }
static void act_menu_tools(void) { topbar.toggle(1); ui_dirty = 1; }

static void act_import(void)
{
    struct ffblk ff;
    int done, p;
    begin_action();
    selector.clear();
    for (p = 0; import_patterns[p]; p++) {
        done = findfirst(import_patterns[p], &ff, 0);       /* DOS find-first / find-next */
        while (!done && selector.add(ff.ff_name)) done = findnext(&ff);
    }
    if (selector.count == 0) { set_status("No image files in this folder"); return; }
    selector.show("Import file");
    keys.set_capture(cap_selector);
}

static void act_export(void)
{
    begin_action();
    export_kind = EXPORT_NATIVE;
    input.show("Export as", img->name, 8, img->ext(), name_filter);
    keys.set_capture(cap_input);
}

static void act_export_ppm(void)
{
    begin_action();
    export_kind = EXPORT_PPM;
    input.show("Export PPM as", img->name, 8, ".PPM", name_filter);
    keys.set_capture(cap_input);
}

static void act_exit(void) { quit_flag = 1; }

static void act_selection(void)
{
    begin_action();
    sel_mode = !sel_mode;
    set_status(sel_mode ? "Selection mode on: drag on the image" : "Selection mode off");
}

static void act_select_all(void)
{
    begin_action();
    has_sel = 1;
    sel_x0 = 0; sel_y0 = 0; sel_x1 = img->w - 1; sel_y1 = img->h - 1;
    set_status("Whole image selected");
}

static void do_effect(const Effect *fx, int param)
{
    int x0 = 0, y0 = 0, x1 = img->w - 1, y1 = img->h - 1, r;
    begin_action();
    if (has_sel) { x0 = sel_x0; y0 = sel_y0; x1 = sel_x1; y1 = sel_y1; }
    r = img->apply(fx, param, x0, y0, x1, y1, undo);
    if (r == 0) set_status("Nothing changed");
    else if (r == 2) set_status("Applied (not enough memory for undo)");
    else set_status("Applied");
}

static void act_bright_up(void)     { do_effect(&fx_bright, BRIGHT_STEP); }
static void act_bright_down(void)   { do_effect(&fx_bright, -BRIGHT_STEP); }
static void act_contrast_up(void)   { do_effect(&fx_contrast, 1); }
static void act_contrast_down(void) { do_effect(&fx_contrast, -1); }
static void act_invert(void)        { do_effect(&fx_invert, 0); }

static void pan(int dx, int dy)
{
    long ox = offx, oy = offy;
    if (topbar.open_menu()) begin_action();         /* a pan key still closes an open drop-down */
    offx += dx; offy += dy;
    view_clamp();
    if (offx != ox || offy != oy) ui_dirty = 1;     /* redraw only if the view really moved */
}

static void act_pan_left(void)  { pan(-PAN_STEP, 0); }
static void act_pan_right(void) { pan(PAN_STEP, 0); }
static void act_pan_up(void)    { pan(0, -PAN_STEP); }
static void act_pan_down(void)  { pan(0, PAN_STEP); }
static void act_zoom_in(void)   { begin_action(); do_zoom(1); }
static void act_zoom_out(void)  { begin_action(); do_zoom(-1); }
static void act_original(void)  { begin_action(); zoom = 0; offx = offy = 0; view_clamp(); }

static void act_help(void)
{
    begin_action();
    help.show("Keyboard shortcuts", help_lines,
              sizeof(help_lines) / sizeof(help_lines[0]), 1);
    keys.block_next(1);             /* the key that closes the help is swallowed */
}

static void act_undo(void)
{
    int ow = img->w, oh = img->h, r;
    begin_action();
    r = undo_apply(*img, undo);
    if (r < 0) { set_status(image_error); return; }
    if (r == 0) { set_status("Nothing to undo"); return; }
    if (img->w != ow || img->h != oh) { has_sel = 0; dragging = 0; view_clamp(); }
    set_status("Undone");
}

static void do_rotate(int clockwise)
{
    int ok;
    begin_action();
    ok = img->rotate(clockwise);
    if (!ok && undo.valid) {                        /* free the undo backup and try again */
        undo_clear(undo);
        ok = img->rotate(clockwise);
    }
    if (!ok) { set_status(image_error); return; }
    undo_set_rotation(undo, clockwise);             /* 'r' turns it back */
    has_sel = 0; dragging = 0;                      /* selection coordinates no longer fit */
    view_clamp();
    set_status(clockwise ? "Rotated right" : "Rotated left");
}

static void act_rotate_left(void)  { do_rotate(0); }
static void act_rotate_right(void) { do_rotate(1); }

static void act_reload(void)
{
    begin_action();
    selector.clear();
    selector.add("No - keep");                      /* first item is selected by default */
    selector.add("Yes - reload");
    selector.show("Discard changes?", "Up/Down  Enter=OK  Esc");
    keys.set_capture(cap_reload);
}

static void act_toggle_bar(void)
{
    begin_action();
    topbar.visible = !topbar.visible;
    view_clamp();
}

static void act_escape(void)
{
    if (topbar.open_menu()) { begin_action(); return; }
    begin_action();
    has_sel = 0; sel_mode = 0; dragging = 0;
    set_status("Selection cleared");
}

/* ---------- menu hook: m , q only work while the File menu is open ---------- */

static void file_hook(Menu *, int is_open)
{
    keys.set_action('m', is_open ? act_import : noop);
    keys.set_action(',', is_open ? act_export : noop);
    keys.set_action('p', is_open ? act_export_ppm : noop);
    keys.set_action('q', is_open ? act_exit : noop);
}

/* ---------- init / input ---------- */

int ui_init(void)
{
    char m[64];

    undo_init(undo);
    img = make_blank();
    if (!img) return 0;
    img->prepare_display();

    file_menu.hook = file_hook;
    topbar.add(&file_menu);
    topbar.add(&tools_menu);

    keys.add('.', act_menu_file);   keys.add('t', act_menu_tools);
    keys.add('m', noop);            keys.add(',', noop);            keys.add('q', noop);
    keys.add('p', noop);
    keys.add('g', act_selection);   keys.add('G', act_select_all);
    keys.add('u', act_bright_up);   keys.add('U', act_bright_down);
    keys.add('i', act_contrast_up); keys.add('I', act_contrast_down);
    keys.add('o', act_invert);
    keys.add('h', act_pan_left);    keys.add('l', act_pan_right);
    keys.add('k', act_pan_up);      keys.add('j', act_pan_down);
    keys.add('d', act_zoom_in);     keys.add('s', act_zoom_out);
    keys.add('a', act_original);
    keys.add('w', act_rotate_left); keys.add('e', act_rotate_right);
    keys.add('/', act_help);        keys.add('r', act_undo);
    keys.add('R', act_reload);
    keys.add(']', act_toggle_bar);  keys.add(27, act_escape);

    sprintf(m, "Press / for help | XMS free: %u KB", xms_free_kb());
    set_status(m);
    return 1;
}

void ui_shutdown(void)
{
    undo_clear(undo);
    delete img;
    img = 0;
}

int ui_quit(void) { return quit_flag; }

void ui_key(int key)
{
    int r = keys.dispatch(key);
    if (r == DISP_BLOCKED && help.visible) {        /* the swallowed key closes the help */
        help.hide();
        ui_dirty = 1;
    }
}

void ui_mouse(int x, int y, int buttons)
{
    int left = buttons & 1, pressed, released, any_pressed;
    int ix, iy, a0, b0, a1, b1;

    pressed = left && !(prev_btn & 1);
    released = !left && (prev_btn & 1);
    any_pressed = (buttons & ~prev_btn) != 0;
    prev_btn = buttons;

    if (help.visible) {                             /* any mouse button closes the help */
        if (any_pressed) { help.hide(); keys.clear_block(); ui_dirty = 1; }
        return;
    }
    if (selector.visible || input.visible || confirm.visible) return;

    if (pressed) {
        if (topbar.click(x, y)) { ui_dirty = 1; return; }
        if (sel_mode && y >= vp_top() && y < STATUS_Y) {
            screen_to_image(x, y, &anch_x, &anch_y);
            press_x = x; press_y = y;
            dragging = 1; has_sel = 1;
            sel_x0 = sel_x1 = anch_x; sel_y0 = sel_y1 = anch_y;
            ui_dirty = 1;
        }
    }
    if (dragging) {
        screen_to_image(x, y, &ix, &iy);
        a0 = anch_x < ix ? anch_x : ix;  a1 = anch_x < ix ? ix : anch_x;
        b0 = anch_y < iy ? anch_y : iy;  b1 = anch_y < iy ? iy : anch_y;
        if (a0 != sel_x0 || a1 != sel_x1 || b0 != sel_y0 || b1 != sel_y1) {
            sel_x0 = a0; sel_x1 = a1; sel_y0 = b0; sel_y1 = b1;
            ui_dirty = 1;
        }
        if (released) {
            dragging = 0;
            if (x == press_x && y == press_y) { has_sel = 0; ui_dirty = 1; }   /* plain click */
        }
    }
}