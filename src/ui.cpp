/* Glue: the generic components get their data and behaviour here. */
#include <stdio.h>
#include <string.h>
#include <dir.h>
#include <mem.h>
#include "compat.h"
#include "gfx.h"
#include "image.h"
#include "keys.h"
#include "menus.h"
#include "topbar.h"
#include "popup.h"
#include "selector.h"
#include "inputfld.h"
#include "ui.h"
#include "xmem.h"

#define PAN_STEP     32
#define BRIGHT_STEP  16
#define STATUS_Y     (SCR_H - CELL_H)

int ui_dirty = 1;

/* ---------- state ---------- */
static Image img;
static Undo  undo;
static int zoom = 0, offx = 0, offy = 0;           /* zoom -10..10, 0 = 1:1; offsets in screen pixels */
static int sel_mode = 0, has_sel = 0;
static int sel_x0, sel_y0, sel_x1, sel_y1;         /* selection in image coordinates */
static int dragging = 0, anch_x, anch_y, press_x, press_y, prev_btn = 0;
static int quit_flag = 0;
static char status[64] = "";
static char pending_path[16];

static ShortcutTable keys;
static TopBar topbar;
static Popup help, confirm;
static Selector selector;
static InputField input;

/* ---------- actions (declared first: the menus point at them) ---------- */
static void act_menu_file(void);   static void act_menu_tools(void);
static void act_import(void);      static void act_export(void);
static void act_exit(void);        static void act_selection(void);
static void act_select_all(void);  static void act_bright_up(void);
static void act_bright_down(void); static void act_contrast_up(void);
static void act_contrast_down(void); static void act_invert(void);
static void act_pan_left(void);    static void act_pan_right(void);
static void act_pan_up(void);      static void act_pan_down(void);
static void act_rotate_left(void); static void act_rotate_right(void);
static void act_reload(void);
static void act_zoom_in(void);     static void act_zoom_out(void);
static void act_original(void);    static void act_help(void);
static void act_undo(void);        static void act_toggle_bar(void);
static void act_escape(void);


static MenuItem file_items[] = {
    { "Import", "m", act_import },
    { "Export", ",", act_export },
    { "Exit",   "q", act_exit }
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
    "In File: m  Import    ,  Export    q  Exit",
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

static void apply_palette(void)
{
    gfx_load_palette(img.pal, img.ncolors);
}

/* ---------- view ---------- */

static int zfactor(void) { return zoom >= 0 ? zoom + 1 : 1 - zoom; }
static int scaled(int n)
{
    int f = zfactor();
    return zoom >= 0 ? n * f : (n + f - 1) / f;
}
static int vp_top(void) { return topbar.visible ? CELL_H : 0; }
static int vp_h(void)   { return STATUS_Y - vp_top(); }

static void view_clamp(void)
{
    int sw = scaled(img.w), sh = scaled(img.h);
    if (sw <= SCR_W) offx = 0;
    else { if (offx < 0) offx = 0; if (offx > sw - SCR_W) offx = sw - SCR_W; }
    if (sh <= vp_h()) offy = 0;
    else { if (offy < 0) offy = 0; if (offy > sh - vp_h()) offy = sh - vp_h(); }
}

/* screen position of the image's top-left corner (the image is centred when it is small) */
static void view_origin(int *ox, int *oy)
{
    int sw = scaled(img.w), sh = scaled(img.h);
    *ox = (sw <= SCR_W) ? (SCR_W - sw) / 2 : -offx;
    *oy = vp_top() + ((sh <= vp_h()) ? (vp_h() - sh) / 2 : -offy);
}

/* screen -> image pixel, clamped to the image (so a drag may leave it) */
static void screen_to_image(int sx, int sy, int *ix, int *iy)
{
    int ox, oy, f = zfactor(), dx, dy;
    view_origin(&ox, &oy);
    dx = sx - ox; dy = sy - oy;
    if (dx < 0) dx = 0;
    if (dy < 0) dy = 0;
    if (zoom >= 0) { *ix = dx / f; *iy = dy / f; }
    else           { *ix = dx * f; *iy = dy * f; }
    if (*ix > img.w - 1) *ix = img.w - 1;
    if (*iy > img.h - 1) *iy = img.h - 1;
}

static void do_zoom(int delta)
{
    int nz = zoom + delta, icx, icy, f;
    if (nz < -10 || nz > 10) return;
    screen_to_image(SCR_W / 2, vp_top() + vp_h() / 2, &icx, &icy);   /* keep the centre */
    zoom = nz;
    f = zfactor();
    if (zoom >= 0) { offx = icx * f - SCR_W / 2; offy = icy * f - vp_h() / 2; }
    else           { offx = icx / f - SCR_W / 2; offy = icy / f - vp_h() / 2; }
    view_clamp();
}

/* ---------- drawing ---------- */

static unsigned char cbuf[SCR_W];
static unsigned char srcbuf[7200];      /* source pixels of one screen row (up to 11x zoom-out) */

static void draw_canvas(void)
{
    int top = vp_top(), vh = vp_h(), f = zfactor();
    int ox, oy, sw, sh, x0, x1, y0, y1, sy, n, k, iy, last_iy = -1;
    int rel, first, count, ix, rep;

    view_origin(&ox, &oy);
    sw = scaled(img.w); sh = scaled(img.h);
    x0 = ox < 0 ? 0 : ox;
    x1 = (ox + sw > SCR_W) ? SCR_W : ox + sw;
    y0 = oy < top ? top : oy;
    y1 = (oy + sh > top + vh) ? top + vh : oy + sh;
    n = x1 - x0;

    /* background only where the image does not cover it: no full prefill, no flicker */
    if (n <= 0 || y1 <= y0) { gfx_fill(0, top, SCR_W, vh, c_dgray); return; }
    gfx_fill(0, top, SCR_W, y0 - top, c_dgray);             /* above */
    gfx_fill(0, y1, SCR_W, top + vh - y1, c_dgray);         /* below */
    gfx_fill(0, y0, x0, y1 - y0, c_dgray);                  /* left  */
    gfx_fill(x1, y0, SCR_W - x1, y1 - y0, c_dgray);         /* right */

    for (sy = y0; sy < y1; sy++) {
        iy = (zoom >= 0) ? (sy - oy) / f : (sy - oy) * f;
        if (iy != last_iy) {                        /* rows of one zoomed pixel are identical */
            last_iy = iy;
            rel = x0 - ox;                          /* first visible column, in screen units */
            if (zoom == 0) {
                image_read(img, rel, iy, n, cbuf);
            } else if (zoom > 0) {
                first = rel / f;
                count = (rel + n - 1) / f - first + 1;
                image_read(img, first, iy, count, srcbuf);
                ix = 0;
                rep = f - rel % f;
                for (k = 0; k < n; k++) {
                    cbuf[k] = srcbuf[ix];
                    if (--rep == 0) { ix++; rep = f; }
                }
            } else {
                first = rel * f;
                count = (n - 1) * f + 1;
                image_read(img, first, iy, count, srcbuf);
                for (k = 0; k < n; k++) cbuf[k] = srcbuf[k * f];
            }
        }
        gfx_putline(x0, sy, cbuf, n);
    }
}
static void draw_selection(void)
{
    int ox, oy, f = zfactor(), a, b, c, d;
    if (!has_sel) return;
    view_origin(&ox, &oy);
    if (zoom >= 0) {
        a = ox + sel_x0 * f; b = oy + sel_y0 * f;
        c = ox + (sel_x1 + 1) * f; d = oy + (sel_y1 + 1) * f;
    } else {
        a = ox + sel_x0 / f; b = oy + sel_y0 / f;
        c = ox + sel_x1 / f + 1; d = oy + sel_y1 / f + 1;
    }
    gfx_frame(a, b, c - a, d - b, c_yellow);
    if (c - a > 2 && d - b > 2) gfx_frame(a + 1, b + 1, c - a - 2, d - b - 2, c_black);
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
    sprintf(buf, " %s.BMP %dx%d | %s | %s%s | %s", img.name, img.w, img.h, zs, ss,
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

/* ---------- modal dialogs (all keys are captured while they are open) ---------- */

static void close_modal(void)
{
    keys.clear_capture();
    selector.hide(); input.hide(); confirm.hide();
    ui_dirty = 1;
}

static void install_image_state(void)
{
    zoom = 0; offx = offy = 0;
    has_sel = 0; dragging = 0;
    undo_clear(undo);
    apply_palette();
    view_clamp();
    ui_dirty = 1;
}

static void cap_selector(int k)
{
    int r = selector.key(k);
    char name[14];
    ui_dirty = 1;
    if (r == SEL_CONTINUE) return;
    strcpy(name, selector.items[selector.sel]);
    close_modal();
    if (r != SEL_PICKED) return;
    if (image_load_bmp(img, name)) {
        install_image_state();
        set_status("Loaded");
    } else {
        set_status(image_error);
    }
}

static void do_save(const char *path)
{
    if (image_save_bmp(img, path)) {
        char msg[40];
        strncpy(img.name, path, strlen(path) - 4);      /* later exports default to this name */
        img.name[strlen(path) - 4] = 0;
        img.is_new = 0;
        sprintf(msg, "Saved %s", path);
        set_status(msg);
    } else {
        set_status(image_error);
    }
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
    sprintf(pending_path, "%s.BMP", input.buf);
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
    char path[16];
    int ok;
    undo_clear(undo);                       /* frees memory before the file is loaded */
    if (img.is_new) {
        ok = image_new(img, 300, 300);      /* nothing on disk: back to a blank canvas */
    } else {
        sprintf(path, "%s.BMP", img.name);
        ok = image_load_bmp(img, path);     /* on failure the current image stays */
    }
    if (ok) {
        install_image_state();
        set_status(img.is_new ? "Canvas reset" : "Reloaded");
    } else {
        set_status(image_error);
    }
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
    int done;
    begin_action();
    selector.clear();
    done = findfirst("*.BMP", &ff, 0);              /* DOS find-first / find-next */
    while (!done && selector.add(ff.ff_name)) done = findnext(&ff);
    if (selector.count == 0) { set_status("No BMP files in this folder"); return; }
    selector.show("Import file");
    keys.set_capture(cap_selector);
}

static void act_export(void)
{
    begin_action();
    input.show("Export as", img.name, 8, ".BMP", name_filter);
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
    sel_x0 = 0; sel_y0 = 0; sel_x1 = img.w - 1; sel_y1 = img.h - 1;
    set_status("Whole image selected");
}

static void do_effect(int kind, int param)
{
    int x0 = 0, y0 = 0, x1 = img.w - 1, y1 = img.h - 1, r;
    begin_action();
    if (has_sel) { x0 = sel_x0; y0 = sel_y0; x1 = sel_x1; y1 = sel_y1; }
    r = image_effect(img, undo, x0, y0, x1, y1, kind, param);
    if (r == 0) set_status("Nothing changed");
    else if (r == 2) set_status("Applied (not enough memory for undo)");
    else set_status("Applied");
}

static void act_bright_up(void)     { do_effect(FX_BRIGHT, BRIGHT_STEP); }
static void act_bright_down(void)   { do_effect(FX_BRIGHT, -BRIGHT_STEP); }
static void act_contrast_up(void)   { do_effect(FX_CONTRAST, 1); }
static void act_contrast_down(void) { do_effect(FX_CONTRAST, -1); }
static void act_invert(void)        { do_effect(FX_INVERT, 0); }

static void pan(int dx, int dy)
{
    int ox = offx, oy = offy;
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
    int ow = img.w, oh = img.h, r;
    begin_action();
    r = undo_apply(img, undo);
    if (r < 0) { set_status(image_error); return; }
    if (r == 0) { set_status("Nothing to undo"); return; }
    if (img.w != ow || img.h != oh) { has_sel = 0; dragging = 0; view_clamp(); }
    set_status("Undone");
}

static void do_rotate(int clockwise)
{
    int ok;
    begin_action();
    ok = image_rotate(img, clockwise);
    if (!ok && undo.valid) {                        /* free the undo backup and try again */
        undo_clear(undo);
        ok = image_rotate(img, clockwise);
    }
    if (!ok) { set_status(image_error); return; }
    undo_set_rotation(undo, clockwise);             /* 'a' turns it back */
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
    keys.set_action('q', is_open ? act_exit : noop);
}

/* ---------- init / input ---------- */

void ui_init(void)
{
    image_init(img);
    undo_init(undo);
    image_new(img, 300, 300);
    apply_palette();

    file_menu.hook = file_hook;
    topbar.add(&file_menu);
    topbar.add(&tools_menu);

    keys.add('.', act_menu_file);   keys.add('t', act_menu_tools);
    keys.add('m', noop);            keys.add(',', noop);            keys.add('q', noop);
    keys.add('g', act_selection);   keys.add('G', act_select_all);
    keys.add('u', act_bright_up);   keys.add('U', act_bright_down);
    keys.add('i', act_contrast_up); keys.add('I', act_contrast_down);
    keys.add('o', act_invert);
    keys.add('h', act_pan_left);    keys.add('l', act_pan_right);
    keys.add('k', act_pan_up);      keys.add('j', act_pan_down);
    keys.add('w', act_rotate_left); keys.add('e', act_rotate_right);
    keys.add('R', act_reload);
    keys.add('d', act_zoom_in);     keys.add('s', act_zoom_out);
    keys.add('a', act_original);
    keys.add('/', act_help);        keys.add('r', act_undo);
    keys.add(']', act_toggle_bar);  keys.add(27, act_escape);

    {
        char m[64];
        sprintf(m, "Press / for help | XMS free: %u KB", xms_free_kb());
        set_status(m);
    }
}

void ui_shutdown(void)
{
    undo_clear(undo);
    image_free(img);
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