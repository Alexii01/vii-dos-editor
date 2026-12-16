/* ui.cpp - glue: the generic components get their data and behaviour here. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <dos.h>
#include <dir.h>
#include "xmem.h"
#include "gfx.h"
#include "store.h"
#include "bitmap.h"
#include "rgb.h"
#include "shape.h"
#include "fx.h"
#include "import.h"
#include "ppmout.h"
#include "keys.h"
#include "menus.h"
#include "topbar.h"
#include "popup.h"
#include "selector.h"
#include "inputfld.h"
#include "clrpick.h"
#include "progress.h"
#include "ui.h"

#define PAN_STEP     32
#define BRIGHT_STEP  16
#define NEW_W        300
#define NEW_H        300

#define EXPORT_NATIVE 0
#define EXPORT_PPM    1

/* the current tool decides what the mouse does on the image */
#define TOOL_SELECT   0
#define TOOL_PICK     1
#define TOOL_PENCIL   2
#define TOOL_FILL     3
#define TOOL_SHAPE    4

#define NUM_RADIUS    0
#define NUM_TOL       1
#define NUM_POLY      2
#define NUM_STAR      3

int ui_dirty = 1;

/* ---------- state ---------- */
static Bitmap *img = 0;
static Undo undo;
static int  zoom = 0;                               /* -10..10, 0 = 1:1 */
static long offx = 0, offy = 0;                     /* view offset in screen pixels */
static int status_visible = 1;
static int tool = TOOL_SELECT;
static int brush_r = 3;                             /* pencil radius in pixels */
static int fill_tol = 0;                            /* fill tolerance, 0..255 */
static int has_sel = 0;
static int sel_x0, sel_y0, sel_x1, sel_y1;          /* selection in image coordinates */
static int dragging = 0, anch_x, anch_y, press_x, press_y, prev_btn = 0;
static int pick_x = -1, pick_y = -1;
static int stroke_btn = 0;                          /* 0 = no stroke, 1 = left button, 2 = right button */
static int stroke_x, stroke_y;
static unsigned char stroke_px[4];
static int rg_on = 0, rg_x0, rg_y0, rg_x1, rg_y1;   /* screen rectangle to repaint after a stroke */
static int quit_flag = 0;
static int export_kind = EXPORT_NATIVE;
static int num_kind = NUM_RADIUS;
static char status[64] = "";
static char pending_path[16];

/* shapes: 0 = none, 1 = being drawn (button down), 2 = pending: waiting for Enter */
static int shape_type = SH_ELLIPSE;
static int poly_sides = 5, star_points = 5;
static int shape_phase = 0;
static ShapeSpec shape;                             /* in image coordinates, without outline width */
static ShapeSpec adj_base;
static int adj_down = 0, adj_shift = 0;
static double adj_px, adj_py;
static int sb_ok = 0, sb_x0, sb_y0, sb_x1, sb_y1;   /* screen rectangle of the pending shape */
static int pv_fill = 0, cl_x0, cl_y0, cl_x1, cl_y1; /* preview: has fill; clip rectangle (inclusive) */
static unsigned pv_fill565, pv_out565;
static Span fspans[SH_MAXSPAN], ospans[SH_MAXSPAN];

static const char *tool_names[] = { "Select", "Eyedropper", "Pencil", "Fill", "Shape" };
static const char *shape_names[] = { "Ellipse", "Rectangle", "Line", "Polygon", "Star" };

/* colours: RGB 0..255; fill can be "none"; the outline has a width in pixels */
static int fill_r = 0,   fill_g = 0, fill_b = 0, fill_none = 0;
static int out_r  = 200, out_g  = 0, out_b  = 0, out_w = 2;
static Chip fill_chip, out_chip;
static int picker_target = 0;                       /* 0 = fill, 1 = outline */
static int pk_old_r, pk_old_g, pk_old_b, pk_old_none, pk_old_w;

static ShortcutTable keys;
static TopBar topbar;
static Popup help, confirm;
static Selector selector;
static InputField input;
static ColorPicker picker;
static Progress progress;

/* ---------- actions (declared first: the menus point at them) ---------- */
static void act_menu_file(void);     static void act_menu_tools(void);
static void act_import(void);        static void act_export(void);
static void act_export_ppm(void);    static void act_exit(void);
static void act_selection(void);     static void act_select_all(void);
static void act_bright_up(void);     static void act_bright_down(void);
static void act_contrast_up(void);   static void act_contrast_down(void);
static void act_invert(void);        static void act_blur(void);
static void act_flip_v(void);        static void act_flip_h(void);
static void act_rot_sel_left(void);  static void act_rot_sel_right(void);
static void act_pan_left(void);      static void act_pan_right(void);
static void act_pan_up(void);        static void act_pan_down(void);
static void act_zoom_in(void);       static void act_zoom_out(void);
static void act_original(void);      static void act_fit(void);
static void act_help(void);          static void act_undo(void);
static void act_toggle_bar(void);    static void act_toggle_status(void);
static void act_escape(void);        static void act_rotate_left(void);
static void act_rotate_right(void);  static void act_reload(void);
static void act_eyedropper(void);    static void act_swap(void);
static void act_fill_color(void);    static void act_out_color(void);
static void act_pencil(void);        static void act_fill_tool(void);
static void act_radius_up(void);     static void act_radius_down(void);
static void act_brush_radius(void);  static void act_fill_tol(void);
static void act_shape_ellipse(void); static void act_shape_rect(void);
static void act_shape_line(void);    static void act_shape_poly(void);
static void act_shape_star(void);    static void act_shape_apply(void);

static MenuItem file_items[] = {
    { "Import",     "m", act_import },
    { "Export",     ",", act_export },
    { "Export PPM", "p", act_export_ppm },
    { "Exit",       "q", act_exit }
};
static MenuItem tools_items[] = {
    { "Select tool",        "g", act_selection },
    { "Select whole image", "G", act_select_all },
    { "Brightness up",      "u", act_bright_up },
    { "Brightness down",    "U", act_bright_down },
    { "Contrast up",        "i", act_contrast_up },
    { "Contrast down",      "I", act_contrast_down },
    { "Invert",             "o", act_invert },
    { "Blur",               "p", act_blur },
    { "Flip vertically",    "W", act_flip_v },
    { "Flip horizontally",  "E", act_flip_h },
    { "Turn pixels left",   "S", act_rot_sel_left },
    { "Turn pixels right",  "D", act_rot_sel_right }
};
static MenuItem paint_items[] = {
    { "Pencil",            "n",   act_pencil },
    { "Fill",              "b",   act_fill_tool },
    { "Eyedropper",        "c",   act_eyedropper },
    { "Swap colours",      "x",   act_swap },
    { "Brush radius...",   "=/-", act_brush_radius },
    { "Fill tolerance...", "",    act_fill_tol }
};
static MenuItem shapes_items[] = {
    { "Ellipse",    "1", act_shape_ellipse },
    { "Rectangle",  "2", act_shape_rect },
    { "Line",       "3", act_shape_line },
    { "Polygon...", "4", act_shape_poly },
    { "Star...",    "5", act_shape_star }
};
static Menu file_menu("File", file_items, 4);
static Menu tools_menu("Tools", tools_items, 12);
static Menu paint_menu("Paint", paint_items, 6);
static Menu shapes_menu("Shapes", shapes_items, 5);

static const char *help_lines[] = {
    "Menus:   .  File      t  Tools",
    "In File: m Import  , Export  p Export PPM  q Exit",
    "",
    "Tools:    g select   n pencil   b fill   c eyedropper",
    "          pencil and fill: left button = fill colour,",
    "          right button = outline colour",
    "          = / -   brush radius up / down",
    "",
    "Shapes:   1 ellipse  2 rectangle  3 line  4 polygon  5 star",
    "          drag with the left button to draw (Shift: circle,",
    "          square, straight line); then drag to move it,",
    "          Shift+drag to turn it; the colours can still be",
    "          changed. Enter applies the shape, Esc cancels it.",
    "          While a shape waits, other edits are refused.",
    "",
    "Colours:  click the two squares at the top right",
    "          z / Z  fill / outline colour dialog",
    "          x      swap the two colours",
    "          eyedropper: left click = fill, right click = outline",
    "",
    "Selection:  g  select tool (drag with the mouse)",
    "            G  select whole image",
    "            Esc  clear selection",
    "            drawing tools only change pixels inside it",
    "",
    "Effects (selection, or whole image if none):",
    "  u / U  brightness up / down",
    "  i / I  contrast up / down",
    "  o      invert",
    "  p      blur",
    "",
    "Selection tools (no selection = whole image):",
    "  W / E  flip vertically / horizontally",
    "  S / D  turn the pixels left / right (needs a selection)",
    "",
    "View:  h j k l  pan left / down / up / right",
    "       d / s    zoom in / out",
    "       a        original size (1:1)",
    "       f        fit the image to the screen",
    "       w / e    rotate the image left / right",
    "",
    "r  undo last change",
    "R  reload from disk",
    "]  show / hide top bar",
    "\\  show / hide status bar",
    "/  this help"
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

/* 1 = refuse: a shape is waiting for Enter or Esc */
static int busy(void)
{
    if (shape_phase == 0) return 0;
    set_status("Finish the shape first: Enter = apply, Esc = cancel");
    return 1;
}

static void show_result(int r)          /* result of an editing function of Bitmap */
{
    if (r < 0) set_status(image_error);
    else if (r == 0) set_status("Nothing changed");
    else if (r == 2) set_status("Applied (not enough memory for undo)");
    else set_status("Applied");
}

static int shift_down(void)             /* BIOS keyboard flags: bit 0 right shift, bit 1 left shift */
{
    return (*(unsigned char far *)MK_FP(0x40, 0x17) & 3) != 0;
}

static int clampd(double v, int lo, int hi)
{
    if (v < lo) return lo;
    if (v > hi) return hi;
    return (int)v;
}

/* ---------- colours ---------- */

static void sync_chips(void)
{
    fill_chip.color = rgb565(fill_r, fill_g, fill_b);
    fill_chip.none = fill_none;
    out_chip.color = rgb565(out_r, out_g, out_b);
    out_chip.none = 0;
    ui_dirty = 1;
}

static void snap_one(int *r, int *g, int *b, const unsigned char far *pal, int n)
{
    int i = palette_nearest(pal, n, *r, *g, *b);
    *r = pal[i * 3]; *g = pal[i * 3 + 1]; *b = pal[i * 3 + 2];
}

/* on a palette image only its own colours can be drawn with */
static void snap_colors(void)
{
    int n = img->palette_count();
    const unsigned char far *pal = img->palette_rgb();
    if (n > 0 && pal) {
        snap_one(&fill_r, &fill_g, &fill_b, pal, n);
        snap_one(&out_r, &out_g, &out_b, pal, n);
    }
    sync_chips();
}

/* the dialog reports every change: the colours follow it live */
static void picker_changed(void)
{
    if (picker_target == 0) {
        fill_r = picker.r; fill_g = picker.g; fill_b = picker.b; fill_none = picker.none;
    } else {
        out_r = picker.r; out_g = picker.g; out_b = picker.b; out_w = picker.thickness;
    }
    sync_chips();
}

static void close_picker(int accept)
{
    if (!accept) {                                  /* Cancel puts the old values back */
        if (picker_target == 0) {
            fill_r = pk_old_r; fill_g = pk_old_g; fill_b = pk_old_b; fill_none = pk_old_none;
        } else {
            out_r = pk_old_r; out_g = pk_old_g; out_b = pk_old_b; out_w = pk_old_w;
        }
    }
    picker.hide();
    keys.clear_capture();
    sync_chips();
    ui_dirty = 1;
}

static void cap_picker(int k)
{
    int r = picker.key(k);
    picker.dirty = 0;
    ui_dirty = 1;
    if (r != CP_CONTINUE) close_picker(r == CP_ACCEPT);
}

static void open_picker(int target)
{
    int n = img->palette_count();
    const unsigned char far *pal = img->palette_rgb();
    begin_action();
    picker_target = target;
    if (target == 0) {
        pk_old_r = fill_r; pk_old_g = fill_g; pk_old_b = fill_b; pk_old_none = fill_none;
        picker.show("Fill colour", fill_r, fill_g, fill_b, fill_none, -1, 1, pal, n);
    } else {
        pk_old_r = out_r; pk_old_g = out_g; pk_old_b = out_b; pk_old_w = out_w;
        picker.show("Outline colour", out_r, out_g, out_b, 0, out_w, 0, pal, n);
    }
    keys.set_capture(cap_picker);
}

static void chip_fill_click(void) { open_picker(0); }
static void chip_out_click(void)  { open_picker(1); }

static void act_fill_color(void) { open_picker(0); }
static void act_out_color(void)  { open_picker(1); }

static void act_swap(void)
{
    int t;
    begin_action();
    t = fill_r; fill_r = out_r; out_r = t;
    t = fill_g; fill_g = out_g; out_g = t;
    t = fill_b; fill_b = out_b; out_b = t;
    sync_chips();
    set_status("Fill and outline colours swapped");
}

/* ---------- tools ---------- */

/* the eyedropper and the shape tool may be chosen while a shape waits; the others may not */
static void set_tool(int t, const char *msg)
{
    if (t != TOOL_PICK && t != TOOL_SHAPE && busy()) return;
    begin_action();
    tool = t;
    dragging = 0;
    pick_x = pick_y = -1;
    set_status(msg);
}

static void act_selection(void)  { set_tool(TOOL_SELECT, "Select tool: drag on the image"); }
static void act_eyedropper(void) { set_tool(TOOL_PICK, "Eyedropper: left click sets fill, right click sets outline"); }
static void act_pencil(void)     { set_tool(TOOL_PENCIL, "Pencil: left button = fill colour, right button = outline colour"); }
static void act_fill_tool(void)  { set_tool(TOOL_FILL, "Fill: left button = fill colour, right button = outline colour"); }

static void tool_label(char *buf)
{
    if (tool == TOOL_PENCIL) sprintf(buf, "Pencil r=%d", brush_r);
    else if (tool == TOOL_FILL) sprintf(buf, "Fill tol=%d", fill_tol);
    else if (tool == TOOL_SHAPE) {
        if (shape_type == SH_POLY) sprintf(buf, "Polygon %d", poly_sides);
        else if (shape_type == SH_STAR) sprintf(buf, "Star %d", star_points);
        else strcpy(buf, shape_names[shape_type]);
    }
    else strcpy(buf, tool_names[tool]);
}

static void act_radius_up(void)
{
    char m[40];
    if (brush_r < 255) brush_r++;
    sprintf(m, "Brush radius %d", brush_r);
    set_status(m);
}

static void act_radius_down(void)
{
    char m[40];
    if (brush_r > 0) brush_r--;
    sprintf(m, "Brush radius %d", brush_r);
    set_status(m);
}

/* ---------- view ---------- */

static int zfactor(void) { return zoom >= 0 ? zoom + 1 : 1 - zoom; }

static long scaled(int n)
{
    int f = zfactor();
    return zoom >= 0 ? (long)n * f : ((long)n + f - 1) / f;
}

static int vp_top(void)   { return topbar.visible ? CELL_H : 0; }
static int status_h(void) { return status_visible ? CELL_H : 0; }
static int status_y(void) { return SCR_H - status_h(); }
static int vp_h(void)     { return SCR_H - status_h() - vp_top(); }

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

/* screen -> continuous image coordinates, not clamped */
static void screen_to_imgf(int sx, int sy, double *fx, double *fy)
{
    long ox, oy;
    int f = zfactor();
    view_origin(&ox, &oy);
    if (zoom >= 0) { *fx = (double)(sx - ox) / f; *fy = (double)(sy - oy) / f; }
    else           { *fx = (double)(sx - ox) * f; *fy = (double)(sy - oy) * f; }
}

/* screen -> image pixel, 0 when the point is not over the image */
static int hit_image(int sx, int sy, int *ix, int *iy)
{
    long ox, oy, dx, dy;
    int f = zfactor();
    view_origin(&ox, &oy);
    dx = sx - ox; dy = sy - oy;
    if (dx < 0 || dy < 0) return 0;
    if (zoom >= 0) { dx /= f; dy /= f; }
    else           { dx *= f; dy *= f; }
    if (dx >= img->w || dy >= img->h) return 0;
    *ix = (int)dx;
    *iy = (int)dy;
    return 1;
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

/* the area that drawing and effects work on: the selection, or the whole image */
static void work_area(int *x0, int *y0, int *x1, int *y1)
{
    if (has_sel) { *x0 = sel_x0; *y0 = sel_y0; *x1 = sel_x1; *y1 = sel_y1; }
    else         { *x0 = 0; *y0 = 0; *x1 = img->w - 1; *y1 = img->h - 1; }
}

/* the same area on the screen (the end is exclusive) */
static void work_screen_rect(long *a, long *b, long *c, long *d)
{
    long ox, oy;
    int x0, y0, x1, y1, f = zfactor();
    work_area(&x0, &y0, &x1, &y1);
    view_origin(&ox, &oy);
    if (zoom >= 0) {
        *a = ox + (long)x0 * f;        *b = oy + (long)y0 * f;
        *c = ox + (long)(x1 + 1) * f;  *d = oy + (long)(y1 + 1) * f;
    } else {
        *a = ox + x0 / f;              *b = oy + y0 / f;
        *c = ox + x1 / f + 1;          *d = oy + y1 / f + 1;
    }
}

/* ---------- repainting a part of the canvas ---------- */

/* a screen rectangle (the end is exclusive) is added to the pending region */
static void region_add_screen(long a, long b, long c, long d)
{
    if (a < 0) a = 0;
    if (c > SCR_W) c = SCR_W;
    if (b < vp_top()) b = vp_top();
    if (d > status_y()) d = status_y();
    if (a >= c || b >= d) return;
    if (!rg_on) {
        rg_x0 = (int)a; rg_y0 = (int)b; rg_x1 = (int)c; rg_y1 = (int)d;
        rg_on = 1;
    } else {
        if (a < rg_x0) rg_x0 = (int)a;
        if (b < rg_y0) rg_y0 = (int)b;
        if (c > rg_x1) rg_x1 = (int)c;
        if (d > rg_y1) rg_y1 = (int)d;
    }
}

/* the screen rectangle that shows the image rectangle ix0,iy0-ix1,iy1 */
static void region_add_image(int ix0, int iy0, int ix1, int iy1)
{
    long ox, oy;
    int f = zfactor();
    view_origin(&ox, &oy);
    if (zoom >= 0)
        region_add_screen(ox + (long)ix0 * f, oy + (long)iy0 * f,
                          ox + (long)(ix1 + 1) * f, oy + (long)(iy1 + 1) * f);
    else
        region_add_screen(ox + ix0 / f, oy + iy0 / f, ox + ix1 / f + 1, oy + iy1 / f + 1);
}

/* ---------- the pending shape on the screen ---------- */

/* the shape in screen coordinates */
static void screen_spec(ShapeSpec *s)
{
    long ox, oy;
    double sc, t;
    view_origin(&ox, &oy);
    sc = (zoom >= 0) ? (double)zfactor() : 1.0 / zfactor();
    *s = shape;
    s->cx = ox + shape.cx * sc;
    s->cy = oy + shape.cy * sc;
    s->rx = shape.rx * sc;
    s->ry = shape.ry * sc;
    t = out_w * sc;
    if (out_w > 0 && t < 1.0) t = 1.0;                  /* never thinner than a screen pixel */
    s->thick = t;
}

/* the screen rectangle that contains the shape (the end is exclusive); 0 = nothing to show */
static int preview_bbox(int *x0, int *y0, int *x1, int *y1)
{
    ShapeSpec s;
    double a, b, c, d;
    if (shape_phase == 0) return 0;
    screen_spec(&s);
    if (!shape_setup(s)) return 0;
    shape_bounds(&a, &b, &c, &d);
    *x0 = clampd(floor(a) - 1, 0, SCR_W);
    *x1 = clampd(ceil(c) + 2, 0, SCR_W);
    *y0 = clampd(floor(b) - 1, vp_top(), status_y());
    *y1 = clampd(ceil(d) + 2, vp_top(), status_y());
    return (*x0 < *x1 && *y0 < *y1);
}

/* called after the shape or its position changed: the old and the new place are repainted */
static void shape_changed(void)
{
    int a, b, c, d;
    if (sb_ok) region_add_screen(sb_x0, sb_y0, sb_x1, sb_y1);
    sb_ok = preview_bbox(&a, &b, &c, &d);
    if (sb_ok) {
        sb_x0 = a; sb_y0 = b; sb_x1 = c; sb_y1 = d;
        region_add_screen(a, b, c, d);
    }
}

/* prepares the drawing of the shape over the canvas; 0 = nothing to draw.
   y0, y1: the screen rows (inclusive) that the shape may touch inside the clip area */
static int preview_prepare(int *y0, int *y1)
{
    ShapeSpec s;
    double a, b, c, d;
    long wa, wb, wc, wd;
    int lo, hi;
    if (shape_phase == 0) return 0;
    screen_spec(&s);
    if (!shape_setup(s)) return 0;
    shape_bounds(&a, &b, &c, &d);
    work_screen_rect(&wa, &wb, &wc, &wd);               /* only the selection (or image) shows the shape */
    cl_x0 = (wa < 0) ? 0 : (wa > SCR_W ? SCR_W : (int)wa);
    cl_x1 = ((wc < 0) ? 0 : (wc > SCR_W ? SCR_W : (int)wc)) - 1;
    cl_y0 = (wb < vp_top()) ? vp_top() : (wb > status_y() ? status_y() : (int)wb);
    cl_y1 = ((wd < vp_top()) ? vp_top() : (wd > status_y() ? status_y() : (int)wd)) - 1;
    lo = (b < cl_y0) ? cl_y0 : (b > cl_y1 ? cl_y1 + 1 : (int)floor(b));
    hi = (d > cl_y1) ? cl_y1 : (d < cl_y0 ? cl_y0 - 1 : (int)ceil(d));
    if (lo > hi) return 0;
    *y0 = lo; *y1 = hi;
    pv_fill = !fill_none;
    pv_fill565 = rgb565(fill_r, fill_g, fill_b);
    pv_out565 = rgb565(out_r, out_g, out_b);
    return 1;
}

static void ov_span(unsigned *buf, int x0, int n, int a, int b, unsigned color)
{
    int k;
    if (a < x0) a = x0;
    if (a < cl_x0) a = cl_x0;
    if (b > x0 + n - 1) b = x0 + n - 1;
    if (b > cl_x1) b = cl_x1;
    for (k = a; k <= b; k++) buf[k - x0] = color;
}

/* paints the shape over the pixels of screen row sy (buf holds the screen pixels x0 .. x0+n-1) */
static void overlay_row(int sy, int x0, int n, unsigned *buf)
{
    int nf, no, i;
    if (sy < cl_y0 || sy > cl_y1) return;
    shape_row(sy + 0.5, pv_fill, fspans, &nf, ospans, &no);
    for (i = 0; i < nf; i++) ov_span(buf, x0, n, fspans[i].x0, fspans[i].x1, pv_fill565);
    for (i = 0; i < no; i++) ov_span(buf, x0, n, ospans[i].x0, ospans[i].x1, pv_out565);
}

/* ---------- drawing ---------- */

static unsigned cbuf[SCR_W + 2];        /* one screen row, RGB565 */
static unsigned obuf[SCR_W + 2];        /* the same row with the shape painted over it */
static unsigned srcbuf[330];            /* source pixels of one row when zoomed in (at most 322) */

/* draws the part of the canvas inside the screen rectangle cx0,cy0-cx1,cy1 (exclusive end);
   full = 1 also paints the background around the image */
static void draw_canvas(int full, int cx0, int cy0, int cx1, int cy1)
{
    int top = vp_top(), vh = vp_h(), f = zfactor();
    long ox, oy, sw, sh, rel;
    int ex0, ey0, ex1, ey1, x0, y0, x1, y1, sy, n, k, iy, last_iy = -1, first, count, ix, rep;
    int pv, pv_y0 = 0, pv_y1 = 0;

    view_origin(&ox, &oy);
    sw = scaled(img->w); sh = scaled(img->h);
    ex0 = (ox < 0) ? 0 : (int)ox;                           /* the image on the screen */
    ex1 = (ox + sw > SCR_W) ? SCR_W : (int)(ox + sw);
    ey0 = (oy < top) ? top : (int)oy;
    ey1 = (oy + sh > top + vh) ? top + vh : (int)(oy + sh);

    if (full) {                                             /* background only where the image is not */
        if (ex1 <= ex0 || ey1 <= ey0) { gfx_fill(0, top, SCR_W, vh, c_dgray); return; }
        gfx_fill(0, top, SCR_W, ey0 - top, c_dgray);             /* above */
        gfx_fill(0, ey1, SCR_W, top + vh - ey1, c_dgray);        /* below */
        gfx_fill(0, ey0, ex0, ey1 - ey0, c_dgray);               /* left  */
        gfx_fill(ex1, ey0, SCR_W - ex1, ey1 - ey0, c_dgray);     /* right */
    }
    x0 = (ex0 > cx0) ? ex0 : cx0;
    x1 = (ex1 < cx1) ? ex1 : cx1;
    y0 = (ey0 > cy0) ? ey0 : cy0;
    y1 = (ey1 < cy1) ? ey1 : cy1;
    n = x1 - x0;
    if (n <= 0 || y1 <= y0) return;

    pv = preview_prepare(&pv_y0, &pv_y1);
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
        if (pv && sy >= pv_y0 && sy <= pv_y1) {
            memcpy(obuf, cbuf, (unsigned)n * 2);            /* cbuf stays clean: rows can repeat */
            overlay_row(sy, x0, n, obuf);
            gfx_putline(x0, sy, obuf, n);
        } else {
            gfx_putline(x0, sy, cbuf, n);
        }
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
    char buf[200], zs[10], ss[40], ts[24];
    int l;
    if (zoom == 0) strcpy(zs, "1:1");
    else if (zoom > 0) sprintf(zs, "x%d", zoom + 1);
    else sprintf(zs, "1/%d", 1 - zoom);
    if (has_sel) sprintf(ss, "sel %d,%d-%d,%d", sel_x0, sel_y0, sel_x1, sel_y1);
    else strcpy(ss, "no selection");
    tool_label(ts);
    sprintf(buf, " %s%s %dx%d | %s | %s%s | %s | %s", img->name, img->ext(), img->w, img->h, zs,
            ts, shape_phase == 2 ? " *" : "", ss, status);
    l = strlen(buf);
    while (l < COLS) buf[l++] = ' ';                /* pad: opaque text replaces the old fill */
    buf[l] = 0;
    gfx_text(0, status_y(), buf, c_black, c_lgray);
}

void ui_draw(void)
{
    rg_on = 0;
    if (help.visible) { help.draw(); return; }      /* replaces every other element */
    draw_canvas(1, 0, vp_top(), SCR_W, vp_top() + vp_h());
    draw_selection();
    sb_ok = preview_bbox(&sb_x0, &sb_y0, &sb_x1, &sb_y1);   /* where the shape is now */
    topbar.draw();
    if (status_visible) draw_status();
    if (selector.visible) selector.draw();
    if (input.visible) input.draw();
    if (confirm.visible) confirm.draw();
    if (picker.visible) picker.draw();
}

int ui_region_pending(void)
{
    return rg_on;
}

void ui_draw_region(void)
{
    if (!rg_on) return;
    draw_canvas(0, rg_x0, rg_y0, rg_x1, rg_y1);
    draw_selection();                               /* the frame may have been painted over */
    rg_on = 0;
}

/* ---------- selection that follows the image ---------- */

/* ow, oh = size of the image before it was turned */
static void sel_follow(int clockwise, int ow, int oh)
{
    int a, b, c, d;
    if (!has_sel) return;
    if (clockwise) { a = oh - 1 - sel_y1; c = oh - 1 - sel_y0; b = sel_x0;          d = sel_x1; }
    else           { a = sel_y0;          c = sel_y1;          b = ow - 1 - sel_x1; d = ow - 1 - sel_x0; }
    sel_x0 = a; sel_y0 = b; sel_x1 = c; sel_y1 = d;
}

/* ---------- bitmaps ---------- */

/* a white true-colour canvas */
static Bitmap *make_blank(void)
{
    Rgb *b = new Rgb;
    if (!b) { image_error = "Not enough memory"; return 0; }
    if (!b->alloc(NEW_W, NEW_H)) { delete b; return 0; }
    if (!store_fill(b->handle, 0UL, 255, (unsigned long)NEW_W * NEW_H * 3)) {
        delete b;
        image_error = "Extended memory error";
        return 0;
    }
    return b;
}

static void install_image_state(void)
{
    zoom = 0; offx = offy = 0;
    has_sel = 0; dragging = 0; stroke_btn = 0;
    shape_phase = 0; adj_down = 0; sb_ok = 0;
    undo_clear(undo);
    img->prepare_display();
    snap_colors();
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

static int digit_filter(int ch)
{
    return (ch >= '0' && ch <= '9') ? ch : 0;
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

/* a number typed into the input field: brush radius, fill tolerance, polygon sides, star points */
static void cap_number(int k)
{
    int r = input.key(k), v;
    char m[48];
    ui_dirty = 1;
    if (r == IN_CONTINUE) return;
    if (r == IN_ACCEPT && input.len == 0) { set_status("Enter a number"); return; }
    if (r != IN_ACCEPT) { close_modal(); return; }

    v = atoi(input.buf);
    if (num_kind == NUM_RADIUS || num_kind == NUM_TOL) {
        if (v > 255) v = 255;
        if (num_kind == NUM_RADIUS) { brush_r = v; sprintf(m, "Brush radius %d", v); }
        else                        { fill_tol = v; sprintf(m, "Fill tolerance %d", v); }
    } else {
        if (v < 3) v = 3;
        if (v > 100) v = 100;
        if (num_kind == NUM_POLY) {
            poly_sides = v; shape_type = SH_POLY;
            sprintf(m, "Polygon with %d sides: drag on the image", v);
        } else {
            star_points = v; shape_type = SH_STAR;
            sprintf(m, "Star with %d points: drag on the image", v);
        }
        tool = TOOL_SHAPE;
        dragging = 0;
    }
    close_modal();
    set_status(m);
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

/* the help scrolls with the cursor keys; any other key closes it */
static void cap_help(int k)
{
    ui_dirty = 1;
    if (help.scrollable()) {
        if (k == 0x148) { help.scroll(-1);    return; }     /* Up */
        if (k == 0x150) { help.scroll(1);     return; }     /* Down */
        if (k == 0x149) { help.scroll(-10);   return; }     /* PgUp */
        if (k == 0x151) { help.scroll(10);    return; }     /* PgDn */
        if (k == 0x147) { help.scroll(-1000); return; }     /* Home */
        if (k == 0x14F) { help.scroll(1000);  return; }     /* End */
    }
    help.hide();
    keys.clear_capture();
}

/* ---------- action implementations ---------- */

static void act_menu_file(void)  { topbar.toggle(0); ui_dirty = 1; }
static void act_menu_tools(void) { topbar.toggle(1); ui_dirty = 1; }

static void act_import(void)
{
    struct ffblk ff;
    int done, p;
    if (busy()) return;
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
    if (busy()) return;
    begin_action();
    export_kind = EXPORT_NATIVE;
    input.show("Export as", img->name, 8, img->ext(), name_filter);
    keys.set_capture(cap_input);
}

static void act_export_ppm(void)
{
    if (busy()) return;
    begin_action();
    export_kind = EXPORT_PPM;
    input.show("Export PPM as", img->name, 8, ".PPM", name_filter);
    keys.set_capture(cap_input);
}

static void act_exit(void) { quit_flag = 1; }

static void act_brush_radius(void)
{
    char t[8];
    begin_action();
    num_kind = NUM_RADIUS;
    sprintf(t, "%d", brush_r);
    input.show("Brush radius", t, 3, " px (0-255)", digit_filter);
    keys.set_capture(cap_number);
}

static void act_fill_tol(void)
{
    char t[8];
    begin_action();
    num_kind = NUM_TOL;
    sprintf(t, "%d", fill_tol);
    input.show("Fill tolerance", t, 3, " (0-255)", digit_filter);
    keys.set_capture(cap_number);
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
    int x0, y0, x1, y1;
    if (busy()) return;
    begin_action();
    work_area(&x0, &y0, &x1, &y1);
    show_result(img->apply(fx, param, x0, y0, x1, y1, undo, &progress));
}

static void act_bright_up(void)     { do_effect(&fx_bright, BRIGHT_STEP); }
static void act_bright_down(void)   { do_effect(&fx_bright, -BRIGHT_STEP); }
static void act_contrast_up(void)   { do_effect(&fx_contrast, 1); }
static void act_contrast_down(void) { do_effect(&fx_contrast, -1); }
static void act_invert(void)        { do_effect(&fx_invert, 0); }
static void act_blur(void)          { do_effect(&fx_blur, 0); }

static void do_flip(int vertical)
{
    int x0, y0, x1, y1;
    if (busy()) return;
    begin_action();
    work_area(&x0, &y0, &x1, &y1);
    show_result(img->flip(vertical, x0, y0, x1, y1, undo, &progress));
}

static void act_flip_v(void) { do_flip(1); }
static void act_flip_h(void) { do_flip(0); }

static void do_rotate_sel(int clockwise)
{
    int r, nx0, ny0, nx1, ny1;
    if (busy()) return;
    begin_action();
    if (!has_sel) { set_status("Select an area first (g, or G for the whole image)"); return; }
    r = img->rotate_sel(clockwise, sel_x0, sel_y0, sel_x1, sel_y1, undo, &progress,
                        &nx0, &ny0, &nx1, &ny1);
    if (r < 0) { set_status(image_error); return; }
    sel_x0 = nx0; sel_y0 = ny0; sel_x1 = nx1; sel_y1 = ny1;     /* the turned block is selected */
    set_status(clockwise ? "Pixels turned right" : "Pixels turned left");
}

static void act_rot_sel_left(void)  { do_rotate_sel(0); }
static void act_rot_sel_right(void) { do_rotate_sel(1); }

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

/* the largest zoom step at which the whole image is visible (small images are enlarged) */
static void act_fit(void)
{
    int z;
    begin_action();
    for (z = 10; z >= -10; z--) {
        zoom = z;
        if (scaled(img->w) <= SCR_W && scaled(img->h) <= vp_h()) break;
    }
    if (z < -10) zoom = -10;
    offx = offy = 0;
    view_clamp();
}

static void act_help(void)
{
    begin_action();
    help.show("Keyboard shortcuts", help_lines,
              sizeof(help_lines) / sizeof(help_lines[0]), 1);
    keys.set_capture(cap_help);
}

static void act_undo(void)
{
    int ow = img->w, oh = img->h, r, rot = undo.valid ? undo.rot : 0;
    if (busy()) return;
    begin_action();
    r = undo_apply(*img, undo, &progress);
    if (r < 0) { set_status(image_error); return; }
    if (r == 0) { set_status("Nothing to undo"); return; }
    if (rot) {                                      /* a rotation was undone: the selection turns back too */
        sel_follow(rot < 0, ow, oh);
        dragging = 0;
        view_clamp();
    }
    set_status("Undone");
}

static void do_rotate(int clockwise)
{
    int ok, ow = img->w, oh = img->h;
    if (busy()) return;
    begin_action();
    ok = img->rotate(clockwise, &progress);
    if (!ok && undo.valid && strcmp(image_error, "Cancelled") != 0) {   /* free the undo backup and try again */
        undo_clear(undo);
        ok = img->rotate(clockwise, &progress);
    }
    if (!ok) { set_status(image_error); return; }
    undo_set_rotation(undo, clockwise);             /* 'r' turns it back */
    sel_follow(clockwise, ow, oh);                  /* the selection turns with the image */
    dragging = 0;
    view_clamp();
    set_status(clockwise ? "Rotated right" : "Rotated left");
}

static void act_rotate_left(void)  { do_rotate(0); }
static void act_rotate_right(void) { do_rotate(1); }

static void act_reload(void)
{
    if (busy()) return;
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

static void act_toggle_status(void)
{
    begin_action();
    status_visible = !status_visible;
    view_clamp();
}

/* ---------- shapes ---------- */

/* the shape that a drag from pixel (ax,ay) to pixel (bx,by) describes */
static void shape_from_drag(int ax, int ay, int bx, int by, int sh)
{
    int dx = bx - ax, dy = by - ay, s, xa, xb, ya, yb;

    shape.type = shape_type;
    shape.sides = (shape_type == SH_STAR) ? star_points : poly_sides;
    shape.angle = 0.0;
    if (shape_type == SH_LINE) {                    /* from the centre of one pixel to the other */
        if (sh) { if (abs(dx) >= abs(dy)) dy = 0; else dx = 0; }
        shape.cx = ax + dx / 2.0 + 0.5;
        shape.cy = ay + dy / 2.0 + 0.5;
        shape.rx = sqrt((double)dx * dx + (double)dy * dy) / 2.0;
        shape.ry = 0.0;
        shape.angle = atan2((double)dy, (double)dx);
    } else {                                        /* the box of the pixels from A to B, both included */
        if (sh) {
            s = (abs(dx) > abs(dy)) ? abs(dx) : abs(dy);
            dx = (dx < 0) ? -s : s;
            dy = (dy < 0) ? -s : s;
        }
        xa = (ax < ax + dx) ? ax : ax + dx;
        xb = ((ax > ax + dx) ? ax : ax + dx) + 1;
        ya = (ay < ay + dy) ? ay : ay + dy;
        yb = ((ay > ay + dy) ? ay : ay + dy) + 1;
        shape.cx = (xa + xb) / 2.0;
        shape.cy = (ya + yb) / 2.0;
        shape.rx = (xb - xa) / 2.0;
        shape.ry = (yb - ya) / 2.0;
    }
}

static void shape_cancel(const char *msg)
{
    if (sb_ok) region_add_screen(sb_x0, sb_y0, sb_x1, sb_y1);
    sb_ok = 0;
    shape_phase = 0;
    adj_down = 0;
    ui_dirty = 1;
    set_status(msg);
}

static void shape_commit(void)
{
    int x0, y0, x1, y1, r;
    unsigned char fpx[4], opx[4];
    ShapeSpec s = shape;

    s.thick = out_w;
    work_area(&x0, &y0, &x1, &y1);
    img->color_bytes(fill_r, fill_g, fill_b, fpx);
    img->color_bytes(out_r, out_g, out_b, opx);
    r = img->draw_shape(undo, s, !fill_none, fpx, opx, x0, y0, x1, y1, &progress);
    shape_phase = 0;
    adj_down = 0;
    sb_ok = 0;
    ui_dirty = 1;
    if (r < 0) set_status(image_error);
    else if (r == 0) set_status("Nothing to paint (the shape is outside the area, or fill is None and the width is 0)");
    else if (r == 2) set_status("Shape applied (not enough memory for undo)");
    else set_status("Shape applied");
}

static void act_shape_apply(void)
{
    if (shape_phase == 2) shape_commit();
}

static void act_escape(void)
{
    if (shape_phase != 0) { shape_cancel("Shape cancelled"); return; }
    if (topbar.open_menu()) { begin_action(); return; }
    begin_action();
    has_sel = 0; dragging = 0;
    set_status("Selection cleared");
}

/* chooses a shape type. While a shape waits, only the same type resumes it. */
static void select_shape(int type)
{
    char t[8];
    begin_action();
    if (shape_phase != 0) {
        if (type == shape_type) {
            tool = TOOL_SHAPE;
            set_status("Drag to move the shape, Shift+drag to turn it, Enter = apply");
        } else {
            busy();
        }
        return;
    }
    if (type == SH_POLY || type == SH_STAR) {       /* these ask for the number of sides first */
        num_kind = (type == SH_POLY) ? NUM_POLY : NUM_STAR;
        sprintf(t, "%d", type == SH_POLY ? poly_sides : star_points);
        input.show(type == SH_POLY ? "Polygon sides" : "Star points", t, 3, " (3-100)", digit_filter);
        keys.set_capture(cap_number);
        return;
    }
    shape_type = type;
    tool = TOOL_SHAPE;
    dragging = 0;
    set_status("Drag on the image to draw (Shift: circle / square / straight line)");
}

static void act_shape_ellipse(void) { select_shape(SH_ELLIPSE); }
static void act_shape_rect(void)    { select_shape(SH_RECT); }
static void act_shape_line(void)    { select_shape(SH_LINE); }
static void act_shape_poly(void)    { select_shape(SH_POLY); }
static void act_shape_star(void)    { select_shape(SH_STAR); }

/* mouse handling of the shape tool */
static void shape_mouse(int x, int y, int pressed, int left, int in_view)
{
    int ix, iy, sh = shift_down();
    double fx, fy, a0, a1;

    if (shape_phase == 0) {
        if (pressed && in_view) {
            screen_to_image(x, y, &anch_x, &anch_y);
            shape_phase = 1;
            adj_down = 0;
            shape_from_drag(anch_x, anch_y, anch_x, anch_y, sh);
            shape_changed();
        }
    } else if (shape_phase == 1) {                  /* the button is down: the shape is being drawn */
        screen_to_image(x, y, &ix, &iy);
        if (left) {
            shape_from_drag(anch_x, anch_y, ix, iy, sh);
            shape_changed();
        } else if (ix == anch_x && iy == anch_y) {
            shape_cancel("No shape: drag to draw one");
        } else {
            shape_phase = 2;
            adj_down = 0;
            ui_dirty = 1;
            set_status("Drag = move, Shift+drag = turn, Enter = apply, Esc = cancel");
        }
    } else {                                        /* waiting for Enter: drag moves, Shift+drag turns */
        screen_to_imgf(x, y, &fx, &fy);
        if (pressed && in_view) {
            adj_down = 1; adj_shift = sh; adj_base = shape; adj_px = fx; adj_py = fy;
        } else if (adj_down && left) {
            if (sh != adj_shift) {                  /* Shift was pressed or released: start from here */
                adj_shift = sh; adj_base = shape; adj_px = fx; adj_py = fy;
            }
            if (sh) {
                a0 = atan2(adj_py - adj_base.cy, adj_px - adj_base.cx);
                a1 = atan2(fy - adj_base.cy, fx - adj_base.cx);
                shape.angle = adj_base.angle + (a1 - a0);
            } else {
                shape.cx = adj_base.cx + (fx - adj_px);
                shape.cy = adj_base.cy + (fy - adj_py);
            }
            shape_changed();
        }
        if (!left) adj_down = 0;
    }
}

/* ---------- menu hook: m , p q only work while the File menu is open ---------- */

static void file_hook(Menu *, int is_open)
{
    keys.set_action('m', is_open ? act_import : noop);
    keys.set_action(',', is_open ? act_export : noop);
    keys.set_action('p', is_open ? act_export_ppm : act_blur);     /* p is blur when the menu is closed */
    keys.set_action('q', is_open ? act_exit : noop);
}

/* ---------- eyedropper, pencil and fill ---------- */

static void pick_color(int sx, int sy, int to_outline)
{
    int ix, iy;
    unsigned char px[8];
    char msg[40];
    if (!hit_image(sx, sy, &ix, &iy)) return;
    if (!img->get_rgb(ix, iy, 1, px)) return;
    if (to_outline) { out_r = px[0]; out_g = px[1]; out_b = px[2]; }
    else            { fill_r = px[0]; fill_g = px[1]; fill_b = px[2]; fill_none = 0; }
    sync_chips();
    sprintf(msg, "%s colour #%02X%02X%02X", to_outline ? "Outline" : "Fill", px[0], px[1], px[2]);
    set_status(msg);
}

/* the colour of a mouse button (1 = left = fill, 2 = right = outline); 0 when there is none to paint with */
static int button_color(int btn, int *r, int *g, int *b)
{
    if (btn == 1) {
        if (fill_none) { set_status("The fill colour is None: pick a colour first"); return 0; }
        *r = fill_r; *g = fill_g; *b = fill_b;
    } else {
        *r = out_r; *g = out_g; *b = out_b;
    }
    return 1;
}

static int begin_stroke(int btn, int sx, int sy)
{
    int ix, iy, r, g, b, x0, y0, x1, y1, bx0, by0, bx1, by1;
    if (!button_color(btn, &r, &g, &b)) return 0;
    if (!hit_image(sx, sy, &ix, &iy)) return 0;
    img->color_bytes(r, g, b, stroke_px);
    work_area(&x0, &y0, &x1, &y1);
    img->stroke_begin(undo);                        /* a stroke without undo is still drawn */
    stroke_btn = btn;
    stroke_x = ix; stroke_y = iy;
    if (img->disc(undo, ix, iy, brush_r, stroke_px, x0, y0, x1, y1, &bx0, &by0, &bx1, &by1))
        region_add_image(bx0, by0, bx1, by1);
    return 1;
}

static void continue_stroke(int sx, int sy)
{
    int ix, iy, x0, y0, x1, y1, bx0, by0, bx1, by1;
    screen_to_image(sx, sy, &ix, &iy);
    if (ix == stroke_x && iy == stroke_y) return;
    work_area(&x0, &y0, &x1, &y1);
    if (img->stroke_line(undo, stroke_x, stroke_y, ix, iy, brush_r, stroke_px,
                         x0, y0, x1, y1, &bx0, &by0, &bx1, &by1))
        region_add_image(bx0, by0, bx1, by1);
    stroke_x = ix; stroke_y = iy;
}

static void end_stroke(void)
{
    int ok = img->stroke_end(undo);
    stroke_btn = 0;
    set_status(ok ? "Stroke painted" : "Stroke painted (it cannot be undone: too much of the image changed)");
}

static void do_flood(int btn, int sx, int sy)
{
    int ix, iy, r, g, b, x0, y0, x1, y1;
    unsigned char px[4];
    if (!button_color(btn, &r, &g, &b)) return;
    if (!hit_image(sx, sy, &ix, &iy)) return;
    img->color_bytes(r, g, b, px);
    work_area(&x0, &y0, &x1, &y1);
    show_result(img->flood(undo, ix, iy, px, fill_tol, x0, y0, x1, y1, &progress));
}

/* ---------- init / input ---------- */

int ui_init(void)
{
    char m[64];

    undo_init(undo);
    img = make_blank();
    if (!img) return 0;
    img->prepare_display();

    fill_chip.click = chip_fill_click;
    out_chip.click = chip_out_click;
    picker.on_change = picker_changed;
    sync_chips();

    file_menu.hook = file_hook;
    topbar.add(&file_menu);
    topbar.add(&tools_menu);
    topbar.add(&paint_menu);
    topbar.add(&shapes_menu);
    topbar.add_chip(&fill_chip);
    topbar.add_chip(&out_chip);

    keys.add('.', act_menu_file);   keys.add('t', act_menu_tools);
    keys.add('m', noop);            keys.add(',', noop);            keys.add('q', noop);
    keys.add('g', act_selection);   keys.add('G', act_select_all);
    keys.add('n', act_pencil);      keys.add('b', act_fill_tool);
    keys.add('c', act_eyedropper);  keys.add('x', act_swap);
    keys.add('z', act_fill_color);  keys.add('Z', act_out_color);
    keys.add('=', act_radius_up);   keys.add('-', act_radius_down);
    keys.add('1', act_shape_ellipse); keys.add('2', act_shape_rect);
    keys.add('3', act_shape_line);  keys.add('4', act_shape_poly);
    keys.add('5', act_shape_star);  keys.add(13, act_shape_apply);
    keys.add('u', act_bright_up);   keys.add('U', act_bright_down);
    keys.add('i', act_contrast_up); keys.add('I', act_contrast_down);
    keys.add('o', act_invert);      keys.add('p', act_blur);
    keys.add('W', act_flip_v);      keys.add('E', act_flip_h);
    keys.add('S', act_rot_sel_left); keys.add('D', act_rot_sel_right);
    keys.add('h', act_pan_left);    keys.add('l', act_pan_right);
    keys.add('k', act_pan_up);      keys.add('j', act_pan_down);
    keys.add('d', act_zoom_in);     keys.add('s', act_zoom_out);
    keys.add('a', act_original);    keys.add('f', act_fit);
    keys.add('w', act_rotate_left); keys.add('e', act_rotate_right);
    keys.add('/', act_help);        keys.add('r', act_undo);
    keys.add('R', act_reload);
    keys.add(']', act_toggle_bar);  keys.add('\\', act_toggle_status);
    keys.add(27, act_escape);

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
    keys.dispatch(key);
}

void ui_mouse(int x, int y, int buttons)
{
    int left = buttons & 1, right = (buttons & 2) != 0, pressed, rpressed, released, any_pressed;
    int ix, iy, a0, b0, a1, b1, r, in_view;

    pressed = left && !(prev_btn & 1);
    rpressed = right && !(prev_btn & 2);
    released = !left && (prev_btn & 1);
    any_pressed = (buttons & ~prev_btn) != 0;
    prev_btn = buttons;

    if (help.visible) {                             /* any mouse button closes the help */
        if (any_pressed) { help.hide(); keys.clear_capture(); ui_dirty = 1; }
        return;
    }
    if (picker.visible) {
        r = picker.mouse(x, y, buttons);
        if (picker.dirty) { picker.dirty = 0; ui_dirty = 1; }
        if (r != CP_CONTINUE) close_picker(r == CP_ACCEPT);
        return;
    }
    if (selector.visible || input.visible || confirm.visible) return;

    if (pressed && topbar.click(x, y)) { ui_dirty = 1; return; }
    in_view = (y >= vp_top() && y < status_y());

    if (tool == TOOL_SELECT) {
        if (pressed && in_view) {
            screen_to_image(x, y, &anch_x, &anch_y);
            press_x = x; press_y = y;
            dragging = 1; has_sel = 1;
            sel_x0 = sel_x1 = anch_x; sel_y0 = sel_y1 = anch_y;
            ui_dirty = 1;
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
    } else if (tool == TOOL_PICK) {
        if ((left || right) && in_view && (pressed || rpressed || x != pick_x || y != pick_y)) {
            pick_x = x; pick_y = y;
            pick_color(x, y, right);                /* the right button picks the outline colour */
        }
        if (!left && !right) pick_x = pick_y = -1;
    } else if (tool == TOOL_PENCIL) {
        if (stroke_btn == 0) {
            if (in_view && pressed) begin_stroke(1, x, y);
            else if (in_view && rpressed) begin_stroke(2, x, y);
        } else if ((stroke_btn == 1 && !left) || (stroke_btn == 2 && !right)) {
            end_stroke();
        } else {
            continue_stroke(x, y);
        }
    } else if (tool == TOOL_FILL) {
        if (in_view && pressed) do_flood(1, x, y);
        else if (in_view && rpressed) do_flood(2, x, y);
    } else if (tool == TOOL_SHAPE) {
        shape_mouse(x, y, pressed, left, in_view);
    }
}