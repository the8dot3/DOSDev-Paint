/* MAIN.C - DOSDev Paint: the screen, the tools, the menus.
 *
 * Part of DOSDev Paint. GPL-2.0-or-later: see LICENSE.
 *
 * Paint is in four parts, and this is the only one that knows there is
 * a screen:
 *   DOC.C      the picture (frames, palette), shapes, pieces, undo
 *   FORMATS.C  reading and writing .DPP, .PCX, .BMP, and C headers
 *   ART.C      the first Paint's HERO.SPR and SHEET.ANI
 *   MAIN.C     what you see and press
 * The menu bar, the dialogs and the mouse come from TKG, the DOSDev
 * Toolkit for graphics screens (TKG.H).
 *
 * How this file is laid out:
 *   1. what Paint remembers         5. the tools
 *   2. where things are on screen   6. commands (the menus)
 *   3. drawing the screen           7. keys and the mouse
 *   4. files                        8. main
 */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "TKG.H"
#include "DOC.H"
#include "FORMATS.H"
#include "DLTKG.H"

#define PAINT_VERSION "0.3.0"

/* ==== 1. what Paint remembers ================================================== */

static Doc doc;                         /* the picture */
static char name[TK_PATH];              /* its file, in the current folder; "" for none yet */
static long saved_mark;                 /* undo_mark() when it was last saved */

enum { PEN, LINE, BOX, OVAL, FILL, PICK, SELECT, TOOLS };
static const char *const tool_names[TOOLS] = { "Pen", "Line", "Box", "Oval", "Fill", "Pick", "Select" };
static int tool = PEN;
static int filled;                      /* boxes and ovals are drawn solid */
static int ink = 9, ink2 = 0;           /* the left button's ink, and the right's */
static int grid = 1, ghost;             /* lines between pixels; the frame before, faintly */
static int zoom = 8;                    /* screen pixels to one of the picture's */
static int ox, oy;                      /* the picture's pixel at the top left of the view */
static int cx, cy;                      /* the cursor: the pixel the keys act on */

/* A rectangle marked with Select, and a piece that has been lifted out
 * (or pasted) and floats over the picture until it is put down. */
static struct { int on, x, y, w, h; } sel;
static struct { int on, x, y; Piece p; } fl;
static Piece clip;                      /* what Copy took */

/* A drag in progress: with a mouse button held, or begun with Space. */
enum { NO_DRAG, DRAWING, MARKING, MOVING };
static int drag, by_keys;
static int ax, ay;                      /* where it began */
static int drag_ink;
static unsigned char *before;           /* the frame as it was when a shape was begun */

static int playing;
static unsigned long play_next;
static char note[80];                   /* what the last command has to say, until the next key */

static int changed(void) { return undo_mark() != saved_mark; }
/* The first Paint's two kinds of file have fixed rules. */
static int old_kind(void) { return doc.kind == KIND_SPRITE || doc.kind == KIND_SHEET; }

/* ==== 2. where things are on the screen ======================================== */

typedef struct { int x, y, w, h; } Rect;
static Rect r_tools, r_view, r_pal, r_strip;
static int pal_cols, swatch;            /* the palette: inks in a row, and a square's size */
static int px0, py0;                    /* where on the screen the view's first pixel is drawn */

static int big(void) { return tkg_w >= 640; }
static int inside(Rect r) { return tkg_in(r.x, r.y, r.w, r.h); }

static void layout(void)
{
    int x, y, w, h, m = big() ? 4 : 2;
    tkg_client(&x, &y, &w, &h);
    r_tools.x = x + m;
    r_tools.y = y + m;
    r_tools.w = 6 * tkg_cw + 8;
    r_tools.h = h - 2 * m;
    r_pal.w = big() ? 168 : 88;
    r_pal.x = x + w - m - r_pal.w;
    r_pal.y = y + m;
    r_pal.h = h - 2 * m;
    r_strip.h = doc.frames > 1 || doc.kind == KIND_SHEET ? (big() ? 44 : 24) : 0;
    r_strip.x = r_tools.x + r_tools.w + m;
    r_strip.w = r_pal.x - m - r_strip.x;
    r_strip.y = y + h - m - r_strip.h;
    r_view.x = r_strip.x;
    r_view.y = y + m;
    r_view.w = r_strip.w;
    r_view.h = r_strip.y - m - r_view.y + (r_strip.h ? 0 : m);
    pal_cols = doc.colours > 16 ? 16 : 8;
    swatch = r_pal.w / pal_cols;
}

/* How many of the picture's pixels the view shows across and down. */
static int seen_w(void) { return r_view.w / zoom < doc.w ? r_view.w / zoom : doc.w; }
static int seen_h(void) { return r_view.h / zoom < doc.h ? r_view.h / zoom : doc.h; }

/* Keep the scroll within the picture, and the cursor within the view. */
static void settle(void)
{
    if (cx < 0) cx = 0;
    if (cy < 0) cy = 0;
    if (cx >= doc.w) cx = doc.w - 1;
    if (cy >= doc.h) cy = doc.h - 1;
    if (cx < ox) ox = cx;
    if (cy < oy) oy = cy;
    if (cx >= ox + seen_w()) ox = cx - seen_w() + 1;
    if (cy >= oy + seen_h()) oy = cy - seen_h() + 1;
    if (ox > doc.w - seen_w()) ox = doc.w - seen_w();
    if (oy > doc.h - seen_h()) oy = doc.h - seen_h();
    if (ox < 0) ox = 0;
    if (oy < 0) oy = 0;
}

static const int zooms[] = { 1, 2, 3, 4, 6, 8, 12, 16, 24, 32 };
#define ZOOMS ((int)(sizeof zooms / sizeof zooms[0]))

/* The biggest zoom at which the whole picture is in view. */
static void zoom_to_fit(void)
{
    int i;
    layout();
    zoom = 1;
    for (i = 0; i < ZOOMS; i++)
        if (doc.w * zooms[i] <= r_view.w && doc.h * zooms[i] <= r_view.h)
            zoom = zooms[i];
    ox = oy = 0;
}

static void zoom_step(int by)
{
    int i, at = 0;
    for (i = 0; i < ZOOMS; i++)
        if (zooms[i] <= zoom)
            at = i;
    at += by;
    if (at >= 0 && at < ZOOMS)
        zoom = zooms[at];
}

/* The picture's pixel under the mouse. Returns 1 if the mouse is in
 * the view (the pixel may still be off the picture's edge). */
static int at_mouse(int *x, int *y)
{
    int dx = tkg_mouse.x - px0, dy = tkg_mouse.y - py0;
    *x = ox + (dx < 0 ? -1 - (-1 - dx) / zoom : dx / zoom);    /* rounds down for negatives too */
    *y = oy + (dy < 0 ? -1 - (-1 - dy) / zoom : dy / zoom);
    return inside(r_view);
}

/* ==== 3. drawing the screen ==================================================== */

static unsigned rgb_of(int i) { return (unsigned)doc.rgb[i][0] << 16 | doc.rgb[i][1] << 8 | doc.rgb[i][2]; }

/* A rectangle, cut to the view: the picture never draws over a panel. */
static void view_fill(int x, int y, int w, int h, unsigned colour)
{
    if (x < r_view.x) { w -= r_view.x - x; x = r_view.x; }
    if (y < r_view.y) { h -= r_view.y - y; y = r_view.y; }
    if (x + w > r_view.x + r_view.w) w = r_view.x + r_view.w - x;
    if (y + h > r_view.y + r_view.h) h = r_view.y + r_view.h - y;
    if (w > 0 && h > 0)
        tkg_fill(x, y, w, h, colour);
}

/* The edge of a rectangle of the picture's pixels, in dashes of black
 * and white, so it shows on any colour. */
static void view_dashes(int x, int y, int w, int h)
{
    int sx = px0 + (x - ox) * zoom, sy = py0 + (y - oy) * zoom, sw = w * zoom, sh = h * zoom, i;
    for (i = 0; i < sw; i++) {
        unsigned c = (i / 3) & 1 ? 0xffffff : 0x000000;
        view_fill(sx + i, sy, 1, 1, c);
        view_fill(sx + i, sy + sh - 1, 1, 1, c);
    }
    for (i = 0; i < sh; i++) {
        unsigned c = (i / 3) & 1 ? 0xffffff : 0x000000;
        view_fill(sx, sy + i, 1, 1, c);
        view_fill(sx + sw - 1, sy + i, 1, 1, c);
    }
}

/* What colour the picture's pixel x, y is shown in. Ink 0 is
 * see-through, shown as a grey checkerboard; with the ghost on, the
 * frame before shows faintly through it. */
static unsigned shown_colour(int x, int y)
{
    int v = doc.frame[doc.at][y * doc.w + x], check = zoom >= 8 ? 1 : 8 / zoom;
    unsigned c;
    if (fl.on && x >= fl.x && y >= fl.y && x < fl.x + fl.p.w && y < fl.y + fl.p.h
        && fl.p.px[(y - fl.y) * fl.p.w + x - fl.x])
        v = fl.p.px[(y - fl.y) * fl.p.w + x - fl.x];    /* the floating piece is on top */
    if (v)
        return rgb_of(v);
    c = (x / check + y / check) & 1 ? 0x9a9a9a : 0x7c7c7c;
    if (ghost && doc.frames > 1) {
        int prev = doc.frame[(doc.at + doc.frames - 1) % doc.frames][y * doc.w + x];
        if (prev)
            c = tkg_blend(c, rgb_of(prev), 3);
    }
    return c;
}

static void draw_view(void)
{
    int x, y, w = seen_w(), h = seen_h();
    int lines = grid && zoom >= 4, cell = zoom - lines;
    px0 = r_view.x + (doc.w * zoom < r_view.w ? (r_view.w - doc.w * zoom) / 2 : 0);
    py0 = r_view.y + (doc.h * zoom < r_view.h ? (r_view.h - doc.h * zoom) / 2 : 0);
    view_fill(px0 - 1, py0 - 1, w * zoom + 2 - lines, h * zoom + 2 - lines, 0x202020);
    for (y = 0; y < h; y++)
        for (x = 0; x < w; x++)
            tkg_fill(px0 + x * zoom, py0 + y * zoom, cell, cell, shown_colour(ox + x, oy + y));
    if (sel.on && !fl.on)
        view_dashes(sel.x, sel.y, sel.w, sel.h);
    if (fl.on)
        view_dashes(fl.x, fl.y, fl.p.w, fl.p.h);
    /* The cursor: a white frame round its pixel, a black one round that. */
    if (!playing) {
        int sx = px0 + (cx - ox) * zoom, sy = py0 + (cy - oy) * zoom, i;
        for (i = 1; i <= 2; i++) {
            unsigned c = i == 1 ? 0xffffff : 0x000000;
            view_fill(sx - i, sy - i, cell + 2 * i, 1, c);
            view_fill(sx - i, sy + cell + i - 1, cell + 2 * i, 1, c);
            view_fill(sx - i, sy - i, 1, cell + 2 * i, c);
            view_fill(sx + cell + i - 1, sy - i, 1, cell + 2 * i, c);
        }
    }
}

static int tool_h(void) { return tkg_bar + 2; }

static void draw_tools(void)
{
    int i;
    for (i = 0; i < TOOLS; i++)
        tkg_button(r_tools.x, r_tools.y + i * tool_h(), r_tools.w, tool_names[i], i == tool);
    tkg_button(r_tools.x, r_tools.y + (TOOLS + 1) * tool_h(), r_tools.w, "Solid", filled);
}

/* A square of the palette with a frame that shows on any colour. */
static void marked(int x, int y, int size, unsigned colour)
{
    tkg_frame(x, y, size, size, 0x000000);
    tkg_frame(x + 1, y + 1, size - 2, size - 2, colour);
}

static int pal_rows(void) { return doc.colours / pal_cols; }

static void draw_palette(void)
{
    int i, y, box = big() ? 28 : 14, x, w, h;
    char text[24];
    for (i = 0; i < doc.colours; i++)
        tkg_fill(r_pal.x + i % pal_cols * swatch, r_pal.y + i / pal_cols * swatch, swatch - 1, swatch - 1, rgb_of(i));
    marked(r_pal.x + ink2 % pal_cols * swatch, r_pal.y + ink2 / pal_cols * swatch, swatch - 1, 0x808080);
    marked(r_pal.x + ink % pal_cols * swatch, r_pal.y + ink / pal_cols * swatch, swatch - 1, 0xffffff);
    /* The two inks, the left button's in front. */
    y = r_pal.y + pal_rows() * swatch + (big() ? 8 : 3);
    tkg_fill(r_pal.x + box / 2, y + box / 2, box, box, rgb_of(ink2));
    tkg_frame(r_pal.x + box / 2, y + box / 2, box, box, tkg_colour(TKG_FRAME));
    tkg_fill(r_pal.x, y, box, box, rgb_of(ink));
    tkg_frame(r_pal.x, y, box, box, tkg_colour(TKG_FRAME));
    snprintf(text, sizeof text, "ink %d", ink);
    tkg_text(r_pal.x + box * 2, y, text, tkg_colour(TKG_DESK_TEXT));
    snprintf(text, sizeof text, "2nd %d", ink2);
    tkg_text(r_pal.x + box * 2, y + tkg_ch + 1, text, tkg_colour(TKG_DESK_TEXT));
    /* The picture at its real size, as much of it as there is room for. */
    y += box * 3 / 2 + (big() ? 10 : 4);
    w = doc.w < r_pal.w - 2 ? doc.w : r_pal.w - 2;
    h = doc.h < r_pal.y + r_pal.h - y - 2 ? doc.h : r_pal.y + r_pal.h - y - 2;
    if (h < 1)
        return;
    tkg_frame(r_pal.x, y, w + 2, h + 2, tkg_colour(TKG_FRAME));
    for (i = 0; i < h; i++)
        for (x = 0; x < w; x++)
            tkg_pixel(r_pal.x + 1 + x, y + 1 + i, shown_colour(x, i));
}

/* The frames, small, in a row; the one being worked on has the focus
 * frame. When there are more than fit, the row starts further along. */
static int strip_first, strip_size;

static void draw_strip(void)
{
    int fit, i, x, y;
    if (!r_strip.h)
        return;
    strip_size = r_strip.h;
    fit = r_strip.w / (strip_size + 2);
    if (fit < 1) fit = 1;
    if (doc.at < strip_first) strip_first = doc.at;
    if (doc.at >= strip_first + fit) strip_first = doc.at - fit + 1;
    for (i = strip_first; i < doc.frames && i < strip_first + fit; i++) {
        int bx = r_strip.x + (i - strip_first) * (strip_size + 2), side = strip_size - 4;
        tkg_fill(bx, r_strip.y, strip_size, strip_size, 0x202020);
        for (y = 0; y < side; y++)
            for (x = 0; x < side; x++) {
                /* The longer side fills the square; the shorter keeps its share. */
                int longer = doc.w > doc.h ? doc.w : doc.h;
                int sx = x * longer / side, sy = y * longer / side;
                if (sx < doc.w && sy < doc.h) {
                    int v = doc.frame[i][sy * doc.w + sx];
                    tkg_pixel(bx + 2 + x, r_strip.y + 2 + y, v ? rgb_of(v) : 0x7c7c7c);
                }
            }
        tkg_frame(bx, r_strip.y, strip_size, strip_size, tkg_colour(i == doc.at ? TKG_FOCUS : TKG_FRAME));
        if (i == doc.at)
            tkg_frame(bx + 1, r_strip.y + 1, strip_size - 2, strip_size - 2, tkg_colour(TKG_FOCUS));
    }
}

static void draw(void)
{
    char text[80], frames[32] = "";
    layout();
    settle();
    draw_view();
    draw_tools();
    draw_palette();
    draw_strip();
    if (doc.frames > 1)
        snprintf(frames, sizeof frames, " %d/%d", doc.at + 1, doc.frames);
    if (note[0])
        snprintf(text, sizeof text, "%s", note);
    else if (big())
        snprintf(text, sizeof text, "%.12s%s %dx%d %d,%d x%d%s", name[0] ? name : "(new)", changed() ? "*" : "",
                 doc.w, doc.h, cx, cy, zoom, frames);
    else
        snprintf(text, sizeof text, "%.12s%s %d,%d%s", name[0] ? name : "(new)", changed() ? "*" : "", cx, cy, frames);
    tkg_status(text);
}

static void say(const char *text) { snprintf(note, sizeof note, "%s", text); }

/* ==== 4. files ================================================================= */

/* Put the floating piece down where it is. */
static void drop(void)
{
    if (fl.on) {
        piece_put(&doc, &fl.p, fl.x, fl.y);
        piece_free(&fl.p);
        fl.on = 0;
    }
    sel.on = 0;
}

/* A picture has just been made or read: everything else starts afresh. */
static void fresh(const char *file)
{
    piece_free(&fl.p);
    fl.on = sel.on = 0;
    drag = NO_DRAG;
    playing = 0;
    undo_clear();
    saved_mark = undo_mark();
    snprintf(name, sizeof name, "%s", file);
    if (ink >= doc.colours) ink = 9;
    if (ink2 >= doc.colours) ink2 = 0;
    cx = cy = 0;
    zoom_to_fit();
}

/* Open a picture. Paint then works in that picture's folder: its header
 * is made beside it, and the file dialog starts there next time. */
static const char *open_path(const char *path)
{
    Doc loaded;
    char dir[TK_PATH];
    const char *base = file_base(path), *e;
    if (base > path) {
        snprintf(dir, sizeof dir, "%.*s", (int)(base - path), path);
        if (strlen(dir) > 1 && dir[strlen(dir) - 1] != ':' && !(strlen(dir) == 3 && dir[1] == ':'))
            dir[strlen(dir) - 1] = 0;                   /* "C:\ART\" is "C:\ART"; "C:\" stays */
        if (chdir(dir) != 0)
            return "That folder can't be gone into.";
    }
    if ((e = pic_load(&loaded, base)) != NULL)
        return e;
    doc_free(&doc);
    doc = loaded;
    fresh(base);
    return NULL;
}

static int save(void);

/* Before the picture is thrown away: 1 to go on, 0 to stay. */
static int may_leave(const char *title)
{
    int answer;
    if (!changed())
        return 1;
    answer = tkg_ask(title, "The picture has changes that aren't saved.", "~S~ave|~D~iscard|Cancel", 0);
    if (answer == 0)
        return save();
    return answer == 1;
}

static int save_as(void)
{
    char path[TK_PATH];
    const char *e;
    Doc *d = &doc;
    snprintf(path, sizeof path, "%s", old_kind() ? "" : name);
    if (tkg_pick_file("Save as", NULL, "DPP;PCX;BMP", path, 1) != 0)
        return 0;
    if (file_kind(path) < 0) {
        tkg_message("Save as", "Give the name an ending: .DPP (Paint's own, which keeps\n"
                    "every frame), .PCX or .BMP.");
        return 0;
    }
    if (doc.frames > 1 && file_kind(path) != KIND_DPP && file_kind(path) != KIND_SHEET
        && tkg_ask("Save as", "This kind of file holds one frame: only the frame being\n"
                   "worked on will be in it. A .DPP keeps them all.", "~S~ave this frame|Cancel", 1) != 0)
        return 0;
    if ((e = pic_save(d, path)) != NULL) {
        tkg_message("Save as", e);
        return 0;
    }
    if (doc.frames > 1 && file_kind(path) != KIND_DPP && file_kind(path) != KIND_SHEET) {
        say("That frame is saved.");                    /* the picture itself keeps its name, and its changes */
        return 0;
    }
    {
        char dir[TK_PATH];
        const char *base = file_base(path);
        snprintf(dir, sizeof dir, "%.*s", (int)(base - path), path);
        if (strlen(dir) > 1 && !(strlen(dir) == 3 && dir[1] == ':'))
            dir[strlen(dir) - 1] = 0;
        if (dir[0] && chdir(dir) != 0) {}               /* the file is there, so the folder is */
        snprintf(name, sizeof name, "%s", base);
    }
    doc.kind = file_kind(name);
    saved_mark = undo_mark();
    say("Saved.");
    return 1;
}

static int save(void)
{
    const char *e;
    drop();
    if (!name[0])
        return save_as();
    if ((doc.kind == KIND_PCX || doc.kind == KIND_BMP) && doc.frames > 1)
        return save_as();                               /* it has grown frames its file can't hold */
    if ((e = pic_save(&doc, name)) != NULL) {
        tkg_message("Save", e);
        return 0;
    }
    saved_mark = undo_mark();
    say("Saved.");
    return 1;
}

/* Save, then write the C header a program includes. */
static void export_header(void)
{
    char made[40], text[80];
    const char *e;
    if (!save())
        return;
    if ((e = pic_export(&doc, name, made)) != NULL) {
        tkg_message("Export", e);
        return;
    }
    snprintf(text, sizeof text, "Saved, and made %s.", made);
    say(text);
}

/* ==== 5. the tools ============================================================= */

static const char *const fixed_text =
    "HERO.SPR and SHEET.ANI are the first Paint's files: 16 x 16,\n"
    "sixteen fixed colours, one frame or four. To do this, first\n"
    "use File > Save as and give the picture a name ending .DPP.";

/* Changes that an old-kind picture can't take: says so, and returns 1. */
static int fixed(const char *title)
{
    if (!old_kind())
        return 0;
    tkg_message(title, fixed_text);
    return 1;
}

static void end_drag(void)
{
    free(before);
    before = NULL;
    drag = NO_DRAG;
    by_keys = 0;
}

/* Give up what is being dragged, as if it had not begun. */
static void cancel_drag(void)
{
    if (drag == DRAWING)
        undo_cancel(&doc);                              /* the picture as it was before the drag */
    if (drag == MARKING)
        sel.on = 0;
    end_drag();
}

static void mark_between(int x0, int y0, int x1, int y1)
{
    if (x0 > x1) { int t = x0; x0 = x1; x1 = t; }
    if (y0 > y1) { int t = y0; y0 = y1; y1 = t; }
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 >= doc.w) x1 = doc.w - 1;
    if (y1 >= doc.h) y1 = doc.h - 1;
    sel.x = x0;
    sel.y = y0;
    sel.w = x1 - x0 + 1;
    sel.h = y1 - y0 + 1;
    sel.on = sel.w > 0 && sel.h > 0;
}

/* Take the marked rectangle out of the picture, to float. */
static int lift(void)
{
    if (!sel.on || fl.on)
        return fl.on;
    undo_remember(&doc);
    if (piece_take(&doc, sel.x, sel.y, sel.w, sel.h, &fl.p) != 0) {
        undo_forget();
        return 0;
    }
    draw_box(&doc, sel.x, sel.y, sel.x + sel.w - 1, sel.y + sel.h - 1, 0, 1);
    fl.x = sel.x;
    fl.y = sel.y;
    fl.on = 1;
    return 1;
}

/* A tool is pressed at x, y: with the ink, or (second) the second ink. */
static void tool_begin(int x, int y, int second)
{
    int with = second ? ink2 : ink;
    drag_ink = with;
    ax = x;
    ay = y;
    switch (tool) {
    case PEN:
        undo_remember(&doc);
        px_set(&doc, x, y, with);
        drag = DRAWING;
        break;
    case LINE: case BOX: case OVAL:
        undo_remember(&doc);
        before = malloc((size_t)doc.w * doc.h);
        if (!before) {
            undo_forget();
            return;
        }
        memcpy(before, doc.frame[doc.at], (size_t)doc.w * doc.h);
        px_set(&doc, x, y, with);
        drag = DRAWING;
        break;
    case FILL:
        undo_remember(&doc);
        if (flood(&doc, x, y, with) == 0)
            undo_forget();                              /* nothing changed: no step to undo */
        break;
    case PICK:
        if (px_get(&doc, x, y) >= 0) {
            if (second) ink2 = px_get(&doc, x, y);
            else ink = px_get(&doc, x, y);
        }
        break;
    case SELECT:
        if (fl.on && x >= fl.x && y >= fl.y && x < fl.x + fl.p.w && y < fl.y + fl.p.h) {
            drag = MOVING;                              /* on the floating piece: move it */
        } else if (!fl.on && sel.on && x >= sel.x && y >= sel.y && x < sel.x + sel.w && y < sel.y + sel.h) {
            if (lift())                                 /* on the marked rectangle: lift it, and move it */
                drag = MOVING;
        } else {
            drop();                                     /* anywhere else: mark anew */
            mark_between(x, y, x, y);
            drag = MARKING;
        }
        if (drag == MOVING) {
            ax = x - fl.x;                              /* where on the piece it was taken hold of */
            ay = y - fl.y;
        }
        break;
    }
}

/* The mouse, or the cursor, has moved to x, y during a drag. */
static void tool_move(int x, int y)
{
    if (drag == MARKING) {
        mark_between(ax, ay, x, y);
    } else if (drag == MOVING) {
        fl.x = x - ax;
        fl.y = y - ay;
    } else if (drag == DRAWING && tool == PEN) {
        draw_line(&doc, ax, ay, x, y, drag_ink);        /* a line from the last place: no gaps in a fast stroke */
        ax = x;
        ay = y;
    } else if (drag == DRAWING) {
        /* A shape is drawn afresh on the frame as it was, each time. */
        memcpy(doc.frame[doc.at], before, (size_t)doc.w * doc.h);
        if (tool == LINE) draw_line(&doc, ax, ay, x, y, drag_ink);
        if (tool == BOX) draw_box(&doc, ax, ay, x, y, drag_ink, filled);
        if (tool == OVAL) draw_oval(&doc, ax, ay, x, y, drag_ink, filled);
    }
}

/* ==== 6. commands ============================================================== */

enum {
    CMD_NEW = 1, CMD_OPEN, CMD_SAVE, CMD_SAVE_AS, CMD_EXPORT, CMD_EXIT,
    CMD_UNDO, CMD_REDO, CMD_CUT, CMD_COPY, CMD_PASTE, CMD_CLEAR, CMD_ALL, CMD_FLIP_H, CMD_FLIP_V, CMD_TURN,
    CMD_TOOL, CMD_SOLID = CMD_TOOL + TOOLS,
    CMD_SIZE, CMD_COLOURS, CMD_EDIT_INK, CMD_SWAP, CMD_GRID, CMD_ZOOM_IN, CMD_ZOOM_OUT, CMD_FIT, CMD_SCREEN,
    CMD_NEXT, CMD_PREV, CMD_ADD, CMD_COPY_FRAME, CMD_DELETE, CMD_PLAY, CMD_SPEED, CMD_GHOST,
    CMD_KEYS, CMD_LEARNER, CMD_ABOUT
};

static int tick_tool(int cmd) { return cmd - CMD_TOOL == tool; }
static int tick_solid(int cmd) { (void)cmd; return filled; }
static int tick_grid(int cmd) { (void)cmd; return grid; }
static int tick_ghost(int cmd) { (void)cmd; return ghost; }
static int tick_256(int cmd) { (void)cmd; return doc.colours == 256; }

static const TK_Item file_items[] = {
    { "~N~ew...", "", 0, CMD_NEW, NULL, NULL },
    { "~O~pen...", "F3", TK_F3, CMD_OPEN, NULL, NULL },
    { "~S~ave", "F2", TK_F2, CMD_SAVE, NULL, NULL },
    { "Save ~a~s...", "", 0, CMD_SAVE_AS, NULL, NULL },
    { "Save and ~e~xport a C header", "E", 'E', CMD_EXPORT, NULL, NULL },
    TK_MENU_LINE,
    TKG_EXIT_ITEMS(CMD_EXIT),
    TK_MENU_END
};
static const TK_Item edit_items[] = {
    { "~U~ndo", "U", 'U', CMD_UNDO, NULL, NULL },
    { "~R~edo", "R", 'R', CMD_REDO, NULL, NULL },
    TK_MENU_LINE,
    { "Cu~t~", "Ctrl+X", TK_CTRL | 'X', CMD_CUT, NULL, NULL },
    { "~C~opy", "Ctrl+C", TK_CTRL | 'C', CMD_COPY, NULL, NULL },
    { "~P~aste", "Ctrl+V", TK_CTRL | 'V', CMD_PASTE, NULL, NULL },
    { "C~l~ear", "Del", TK_DEL, CMD_CLEAR, NULL, NULL },
    { "Select ~a~ll", "Ctrl+A", TK_CTRL | 'A', CMD_ALL, NULL, NULL },
    TK_MENU_LINE,
    { "Flip left to ri~g~ht", "H", 'H', CMD_FLIP_H, NULL, NULL },
    { "Flip top to ~b~ottom", "V", 'V', CMD_FLIP_V, NULL, NULL },
    { "Tur~n~ a quarter", "T", 'T', CMD_TURN, NULL, NULL },
    TK_MENU_END
};
static const TK_Item tool_items[] = {
    { "~P~en", "K", 'K', CMD_TOOL + PEN, tick_tool, NULL },
    { "~L~ine", "L", 'L', CMD_TOOL + LINE, tick_tool, NULL },
    { "~B~ox", "W", 'W', CMD_TOOL + BOX, tick_tool, NULL },
    { "~O~val", "O", 'O', CMD_TOOL + OVAL, tick_tool, NULL },
    { "~F~ill", "", 0, CMD_TOOL + FILL, tick_tool, NULL },
    { "Pic~k~ an ink", "", 0, CMD_TOOL + PICK, tick_tool, NULL },
    { "~S~elect", "Y", 'Y', CMD_TOOL + SELECT, tick_tool, NULL },
    TK_MENU_LINE,
    { "Boxes and ovals sol~i~d", "I", 'I', CMD_SOLID, tick_solid, NULL },
    TK_MENU_END
};
static const TK_Item picture_items[] = {
    { "~S~ize...", "", 0, CMD_SIZE, NULL, NULL },
    { "~2~56 colours", "", 0, CMD_COLOURS, tick_256, NULL },
    { "~C~hange this ink's colour...", "J", 'J', CMD_EDIT_INK, NULL, NULL },
    { "S~w~ap the two inks", "Q", 'Q', CMD_SWAP, NULL, NULL },
    TK_MENU_LINE,
    { "~G~rid", "G", 'G', CMD_GRID, tick_grid, NULL },
    { "Zoom ~i~n", "Z", 'Z', CMD_ZOOM_IN, NULL, NULL },
    { "Zoom ~o~ut", "-", '-', CMD_ZOOM_OUT, NULL, NULL },
    { "Whole picture in ~v~iew", "", 0, CMD_FIT, NULL, NULL },
    { "Screen si~z~e", "M", 'M', CMD_SCREEN, NULL, NULL },
    TK_MENU_END
};
static const TK_Item frame_items[] = {
    { "~N~ext", "N", 'N', CMD_NEXT, NULL, NULL },
    { "~B~efore", "B", 'B', CMD_PREV, NULL, NULL },
    TK_MENU_LINE,
    { "New ~f~rame", "Ins", TK_INS, CMD_ADD, NULL, NULL },
    { "~C~opy this frame to the next", "D", 'D', CMD_COPY_FRAME, NULL, NULL },
    { "~D~elete this frame", "", 0, CMD_DELETE, NULL, NULL },
    TK_MENU_LINE,
    { "~P~lay", "A", 'A', CMD_PLAY, NULL, NULL },
    { "~S~peed...", "", 0, CMD_SPEED, NULL, NULL },
    { "~G~host of the frame before", "", 0, CMD_GHOST, tick_ghost, NULL },
    TK_MENU_END
};
static const TK_Item help_items[] = {
    { "~K~eys", "F1", TK_F1, CMD_KEYS, NULL, NULL },
    { "The ~L~earner", "Alt+L", TK_ALT | 'L', CMD_LEARNER, NULL, NULL },
    { "~A~bout", "", 0, CMD_ABOUT, NULL, NULL },
    TK_MENU_END
};
static const TK_Menu menus[] = {
    { "~F~ile", file_items, NULL }, { "~E~dit", edit_items, NULL }, { "~T~ools", tool_items, NULL },
    { "~I~mage", picture_items, NULL }, { "F~r~ames", frame_items, NULL }, { "~H~elp", help_items, NULL },
    { NULL }
};
static int on_big(void) { return big(); }
static const TK_KeyItem keys[] = {
    { "F1 Keys", TK_F1, NULL }, { "F2 Save", TK_F2, on_big }, { "F3 Open", TK_F3, on_big },
    { "F10 Menu", TK_F10, NULL }, { NULL }
};

static const char *const key_lines[] = {
    "Arrows      move the cursor",
    "Ctrl+Arrows move it 8 at a time",
    "Space       use the tool here",
    "            (shapes: start, end)",
    "X           rub out this pixel",
    "F           fill from here",
    "P           pick up this ink",
    "0-9, C      choose ink, next ink",
    "Q           swap the two inks",
    "J           change ink's colour",
    "K L W O Y   Pen Line Box Oval Select",
    "I           shapes solid or not",
    "U, R        undo, redo",
    "H, V, T     flip, flip, turn",
    "Ctrl+X C V  cut, copy, paste",
    "Del         clear what is marked",
    "Ctrl+A      mark everything",
    "Enter       put the piece down",
    "Esc         give up; leave Paint",
    "G           grid",
    "Z, -        zoom in, zoom out",
    "M           screen size",
    "N, B        next frame, before",
    "Ins, D      new frame, copy frame",
    "A           play the frames",
    "Alt+L       the Learner: lessons, manuals",
    "F2 or S     save",
    "E           save, export header",
    "F3          open",
    "Left button draws with the ink,",
    "right button with the second ink.",
    "Wheel       zoom"
};

/* Two whole numbers out of what was typed: "32 x 24", "32,24", "32 24". */
static int two_numbers(const char *text, int *a, int *b)
{
    char *end;
    *a = (int)strtol(text, &end, 10);
    while (*end && !isdigit((unsigned char)*end))
        end++;
    *b = (int)strtol(end, &end, 10);
    return *a > 0 && *b > 0;
}

static void cmd_new(void)
{
    char text[24];
    Doc made;
    int w, h;
    if (!may_leave("New"))
        return;
    snprintf(text, sizeof text, "%d x %d", doc.w, doc.h);
    if (tkg_input("New", "Width and height in pixels:", text, sizeof text) != 0)
        return;
    if (!two_numbers(text, &w, &h) || !doc_fits(w, h, 1) || doc_new(&made, w, h) != 0) {
        tkg_message("New", "Type two numbers, like 32 x 32.\nA picture can be up to 640 x 480.");
        return;
    }
    doc_free(&doc);
    doc = made;
    fresh("");
}

static void cmd_open(void)
{
    char path[TK_PATH] = "";
    const char *e;
    if (!may_leave("Open"))
        return;
    if (tkg_pick_file("Open", NULL, "DPP;PCX;BMP;SPR;ANI", path, 0) != 0)
        return;
    if ((e = open_path(path)) != NULL)
        tkg_message("Open", e);
}

static void cmd_size(void)
{
    char text[24];
    int w, h;
    if (fixed("Size"))
        return;
    drop();
    snprintf(text, sizeof text, "%d x %d", doc.w, doc.h);
    if (tkg_input("Size", "New width and height (what no longer fits is cut off):", text, sizeof text) != 0)
        return;
    if (!two_numbers(text, &w, &h) || !doc_fits(w, h, doc.frames)) {
        tkg_message("Size", "Type two numbers, like 32 x 32. A picture can be up to\n"
                    "640 x 480, and smaller when it has many frames.");
        return;
    }
    undo_remember(&doc);
    if (doc_resize(&doc, w, h) != 0) {
        undo_forget();
        tkg_message("Size", "There isn't enough memory for that size.");
        return;
    }
    zoom_to_fit();
}

/* A dialog of Paint's own: three bars for red, green and blue. The
 * picture behind it is redrawn each time round (TKG's rule G3), so the
 * colour is seen changing in the picture itself while the bars move. */
static void cmd_edit_ink(void)
{
    static const char *const parts[3] = { "Red", "Green", "Blue" };
    unsigned char was[3], now[3];
    int row = 0, x, y, i, k;
    int bar = big() ? 256 : 128, w = bar + 16 * tkg_cw, h = 7 * tkg_bar + tkg_ch;
    char title[24], text[8];
    if (fixed("Colour"))
        return;
    memcpy(was, doc.rgb[ink], 3);
    snprintf(title, sizeof title, "Ink %d", ink);
    for (;;) {
        int bx, ok_x, cancel_x, by;
        tkg_dialog(w, h, title, &x, &y);
        bx = x + 8 * tkg_cw;
        tkg_fill(x + 2 * tkg_cw, y + tkg_bar, w - 4 * tkg_cw, tkg_bar, rgb_of(ink));
        tkg_frame(x + 2 * tkg_cw, y + tkg_bar, w - 4 * tkg_cw, tkg_bar, tkg_colour(TKG_FRAME));
        for (i = 0; i < 3; i++) {
            int ry = y + (i + 2) * tkg_bar + tkg_ch, v = doc.rgb[ink][i];
            unsigned full = i == 0 ? 0xff0000 : i == 1 ? 0x00ff00 : 0x0000ff;
            tkg_text(x + 2 * tkg_cw, ry + (tkg_bar - tkg_ch) / 2, parts[i], tkg_colour(TKG_BOX_TEXT));
            tkg_fill(bx, ry + 2, bar, tkg_bar - 4, tkg_colour(TKG_FIELD));
            tkg_fill(bx, ry + 2, v * bar / 255, tkg_bar - 4, full);
            tkg_frame(bx - 1, ry + 1, bar + 2, tkg_bar - 2, tkg_colour(i == row ? TKG_FOCUS : TKG_FRAME));
            snprintf(text, sizeof text, "%3d", v);
            tkg_text(bx + bar + tkg_cw, ry + (tkg_bar - tkg_ch) / 2, text, tkg_colour(TKG_BOX_TEXT));
        }
        by = y + h - tkg_bar - tkg_ch / 2;
        ok_x = x + w / 2 - 11 * tkg_cw;
        cancel_x = x + w / 2 + tkg_cw;
        tkg_button(ok_x, by, 10 * tkg_cw, "OK", 0);
        tkg_button(cancel_x, by, 10 * tkg_cw, "Cancel", 0);
        tkg_show();
        k = tkg_key();
        if (k == TK_MOUSE && (tkg_mouse.event == TK_PRESS || tkg_mouse.event == TK_DRAG)) {
            for (i = 0; i < 3; i++)
                if (tkg_in(bx - 4, y + (i + 2) * tkg_bar + tkg_ch, bar + 8, tkg_bar)) {
                    int v = (tkg_mouse.x - bx) * 255 / (bar - 1);
                    row = i;
                    doc.rgb[ink][i] = (unsigned char)(v < 0 ? 0 : v > 255 ? 255 : v);
                }
            if (tkg_mouse.event == TK_PRESS && tkg_in(ok_x, by, 10 * tkg_cw, tkg_bar)) k = TK_ENTER;
            if (tkg_mouse.event == TK_PRESS && tkg_in(cancel_x, by, 10 * tkg_cw, tkg_bar)) k = TK_ESC;
        }
        if (k == TK_UP) row = (row + 2) % 3;
        if (k == TK_DOWN || k == TK_TAB) row = (row + 1) % 3;
        if (k == TK_LEFT || k == TK_RIGHT || k == TK_PGUP || k == TK_PGDN || k == TK_HOME || k == TK_END) {
            int v = doc.rgb[ink][row];
            v += k == TK_LEFT ? -1 : k == TK_RIGHT ? 1 : k == TK_PGDN ? -16 : k == TK_PGUP ? 16 : 0;
            if (k == TK_HOME) v = 0;
            if (k == TK_END) v = 255;
            doc.rgb[ink][row] = (unsigned char)(v < 0 ? 0 : v > 255 ? 255 : v);
        }
        if (k == TK_ESC || k == TK_ENTER)
            break;
    }
    /* The colour was changed in place, to be seen. Put the old one back,
     * and if the answer was OK make the change properly, with its undo. */
    memcpy(now, doc.rgb[ink], 3);
    memcpy(doc.rgb[ink], was, 3);
    if (k == TK_ENTER && memcmp(was, now, 3)) {
        undo_remember(&doc);
        memcpy(doc.rgb[ink], now, 3);
    }
}

/* Flip or turn: the floating piece if there is one, the marked
 * rectangle (which is lifted for it), or else the whole frame. */
static void cmd_shape(int cmd)
{
    if (sel.on && !fl.on)
        lift();
    if (fl.on) {
        if (cmd == CMD_TURN) piece_turn(&fl.p);
        else piece_flip(&fl.p, cmd == CMD_FLIP_V);
        return;
    }
    if (cmd == CMD_TURN && doc.w != doc.h) {
        tkg_message("Turn", "Only a square picture can turn as a whole.\nMark a part with Select to turn that.");
        return;
    }
    undo_remember(&doc);
    if (cmd == CMD_TURN) frame_turn(&doc);
    else frame_flip(&doc, cmd == CMD_FLIP_V);
}

static void cmd_copy(int cut)
{
    Piece taken;
    int ok;
    if (fl.on) {                                        /* the floating piece itself */
        Doc one;
        if (doc_new(&one, fl.p.w, fl.p.h) != 0)
            return;
        memcpy(one.frame[0], fl.p.px, (size_t)fl.p.w * fl.p.h);
        ok = piece_take(&one, 0, 0, fl.p.w, fl.p.h, &taken) == 0;
        doc_free(&one);
        if (cut && ok) {
            piece_free(&fl.p);
            fl.on = sel.on = 0;
        }
    } else {
        if (!sel.on)
            mark_between(0, 0, doc.w - 1, doc.h - 1);
        ok = piece_take(&doc, sel.x, sel.y, sel.w, sel.h, &taken) == 0;
        if (cut && ok) {
            undo_remember(&doc);
            draw_box(&doc, sel.x, sel.y, sel.x + sel.w - 1, sel.y + sel.h - 1, 0, 1);
            sel.on = 0;
        }
    }
    if (ok) {
        piece_free(&clip);
        clip = taken;
        say(cut ? "Cut." : "Copied.");
    }
}

static void cmd_paste(void)
{
    Doc one;
    if (!clip.px) {
        say("Nothing has been copied yet.");
        return;
    }
    drop();
    /* The piece that floats is a copy: what was copied can be pasted again. */
    if (doc_new(&one, clip.w, clip.h) != 0)
        return;
    memcpy(one.frame[0], clip.px, (size_t)clip.w * clip.h);
    undo_remember(&doc);
    if (piece_take(&one, 0, 0, clip.w, clip.h, &fl.p) == 0) {
        fl.x = cx;
        fl.y = cy;
        if (fl.x + fl.p.w > doc.w) fl.x = doc.w - fl.p.w;
        if (fl.y + fl.p.h > doc.h) fl.y = doc.h - fl.p.h;
        if (fl.x < 0) fl.x = 0;
        if (fl.y < 0) fl.y = 0;
        fl.on = 1;
        tool = SELECT;
    } else
        undo_forget();
    doc_free(&one);
}

static void cmd_clear(void)
{
    if (fl.on) {                                        /* the piece is thrown away */
        piece_free(&fl.p);
        fl.on = sel.on = 0;
    } else if (sel.on) {
        undo_remember(&doc);
        draw_box(&doc, sel.x, sel.y, sel.x + sel.w - 1, sel.y + sel.h - 1, 0, 1);
        sel.on = 0;
    }
}

static void cmd_frames(int cmd)
{
    char text[12];
    drop();
    switch (cmd) {
    case CMD_NEXT:
        doc.at = (doc.at + 1) % doc.frames;
        break;
    case CMD_PREV:
        doc.at = (doc.at + doc.frames - 1) % doc.frames;
        break;
    case CMD_ADD:
        if (fixed("New frame"))
            break;
        undo_remember(&doc);
        if (frame_add(&doc, 0) != 0) {
            undo_forget();
            tkg_message("New frame", "There is no room for another frame.");
        }
        break;
    case CMD_COPY_FRAME:
        undo_remember(&doc);
        if (old_kind()) {                               /* the number of frames is fixed: copy over the next */
            int next = (doc.at + 1) % doc.frames;
            memcpy(doc.frame[next], doc.frame[doc.at], (size_t)doc.w * doc.h);
            doc.at = next;
        } else if (frame_add(&doc, 1) != 0) {
            undo_forget();
            tkg_message("Copy frame", "There is no room for another frame.");
        }
        break;
    case CMD_DELETE:
        if (fixed("Delete frame"))
            break;
        if (doc.frames < 2) {
            say("The only frame can't be deleted.");
            break;
        }
        undo_remember(&doc);
        frame_delete(&doc);
        break;
    case CMD_PLAY:
        if (playing) {
            playing = 0;
            break;
        }
        if (doc.frames < 2) {
            say("There is only one frame to play.");
            break;
        }
        playing = 1;
        play_next = tkg_ms() + (unsigned long)doc.ms;
        say("Playing. Any key stops.");
        break;
    case CMD_SPEED:
        snprintf(text, sizeof text, "%d", doc.ms);
        if (tkg_input("Speed", "Milliseconds a frame is shown (150 is lively):", text, sizeof text) == 0) {
            int ms = atoi(text);
            if (ms >= 10 && ms <= 5000 && ms != doc.ms) {
                undo_remember(&doc);
                doc.ms = ms;
            } else if (ms < 10 || ms > 5000)
                tkg_message("Speed", "Type a number from 10 to 5000.");
        }
        break;
    case CMD_GHOST:
        ghost = !ghost;
        break;
    }
}

static void command(int cmd)
{
    if (drag != NO_DRAG)
        cancel_drag();
    if (playing && cmd != CMD_PLAY)
        playing = 0;
    if (cmd >= CMD_TOOL && cmd < CMD_TOOL + TOOLS) {
        if (cmd - CMD_TOOL != SELECT)
            drop();
        tool = cmd - CMD_TOOL;
        return;
    }
    switch (cmd) {
    case CMD_NEW: cmd_new(); break;
    case CMD_OPEN: cmd_open(); break;
    case CMD_SAVE: save(); break;
    case CMD_SAVE_AS: drop(); save_as(); break;
    case CMD_EXPORT: export_header(); break;
    case CMD_EXIT:
        if (may_leave("Exit"))
            tkg_quit();
        break;
    case CMD_UNDO:
        if (fl.on) {                                    /* the piece's lifting or pasting is the last step */
            piece_free(&fl.p);
            fl.on = 0;
        }
        sel.on = 0;
        say(undo_back(&doc) ? "Undone." : "Nothing to undo.");
        break;
    case CMD_REDO:
        drop();
        say(undo_again(&doc) ? "Redone." : "Nothing to redo.");
        break;
    case CMD_CUT: cmd_copy(1); break;
    case CMD_COPY: cmd_copy(0); break;
    case CMD_PASTE: cmd_paste(); break;
    case CMD_CLEAR: cmd_clear(); break;
    case CMD_ALL:
        drop();
        mark_between(0, 0, doc.w - 1, doc.h - 1);
        tool = SELECT;
        break;
    case CMD_FLIP_H: case CMD_FLIP_V: case CMD_TURN: cmd_shape(cmd); break;
    case CMD_SOLID: filled = !filled; break;
    case CMD_SIZE: cmd_size(); break;
    case CMD_COLOURS:
        if (fixed("Colours"))
            break;
        drop();
        undo_remember(&doc);
        if (doc.colours == 256) {
            /* Back to sixteen: inks above 15 have nowhere to go. */
            int f, i, lost = 0;
            for (f = 0; f < doc.frames; f++)
                for (i = 0; i < doc.w * doc.h; i++)
                    lost += doc.frame[f][i] > 15;
            if (lost) {
                undo_forget();
                tkg_message("Colours", "The picture uses inks above 15, which a picture of\nsixteen colours hasn't got.");
                break;
            }
            doc.colours = 16;
            if (ink > 15) ink = 9;
            if (ink2 > 15) ink2 = 0;
        } else
            doc.colours = 256;
        break;
    case CMD_EDIT_INK: cmd_edit_ink(); break;
    case CMD_SWAP: { int t = ink; ink = ink2; ink2 = t; } break;
    case CMD_GRID: grid = !grid; break;
    case CMD_ZOOM_IN: zoom_step(1); break;
    case CMD_ZOOM_OUT: zoom_step(-1); break;
    case CMD_FIT: zoom_to_fit(); break;
    case CMD_SCREEN:
        if (tkg_set_size(big()) != 0)
            tkg_message("Screen size", "This display hasn't got the other size.");
        zoom_to_fit();
        break;
    case CMD_NEXT: case CMD_PREV: case CMD_ADD: case CMD_COPY_FRAME: case CMD_DELETE:
    case CMD_PLAY: case CMD_SPEED: case CMD_GHOST:
        cmd_frames(cmd);
        break;
    case CMD_KEYS:
        tkg_pick("Keys (Esc closes)", key_lines, (int)(sizeof key_lines / sizeof key_lines[0]), 0);
        break;
    case CMD_LEARNER:
        /* The Learner (DL): the lesson of the project Paint was started
         * in, its README and notes, and DOSDev's shelf. A picture's
         * file is in the current folder, so that is the project's. */
        dl_tkg_learner(".");
        break;
    case CMD_ABOUT:
        tkg_message("About", "DOSDev Paint " PAINT_VERSION "\n\nA pixel editor for DOS: sprites, pictures and\n"
                    "animations in up to 256 colours.\n\nFree software, GPL-2.0-or-later.");
        break;
    }
}

/* ==== 7. keys and the mouse ==================================================== */

/* Space: the tool, at the cursor, without a mouse. A shape or a marking
 * begins with one press and ends with the next; the arrows in between
 * stretch it. */
static void space(void)
{
    if (drag != NO_DRAG) {
        end_drag();
        return;
    }
    tool_begin(cx, cy, 0);
    if (drag != NO_DRAG && tool != PEN)
        by_keys = 1;
    else
        end_drag();
}

static void arrow(int dx, int dy)
{
    if (fl.on && drag == NO_DRAG) {                     /* a floating piece: the arrows move it */
        fl.x += dx;
        fl.y += dy;
        return;
    }
    cx += dx;
    cy += dy;
    settle();
    if (drag != NO_DRAG && by_keys)
        tool_move(cx, cy);
}

static int mouse(void)
{
    int x, y, in_view = at_mouse(&x, &y), i;
    if (tkg_mouse.event == TK_WHEEL && in_view) {
        zoom_step(tkg_mouse.wheel < 0 ? 1 : -1);
        return 1;
    }
    if (tkg_mouse.event == TK_RELEASE) {
        if (drag != NO_DRAG && !by_keys) {
            if (drag == MARKING && sel.w == 1 && sel.h == 1 && ax == x && ay == y)
                sel.on = 0;                             /* a press without a drag marks nothing */
            end_drag();
        }
        return 1;
    }
    if (tkg_mouse.event == TK_DRAG) {
        if (drag != NO_DRAG && !by_keys) {
            tool_move(x, y);
            if (x >= 0 && y >= 0 && x < doc.w && y < doc.h) {
                cx = x;
                cy = y;
            }
        }
        return 1;
    }
    if (tkg_mouse.event != TK_PRESS && tkg_mouse.event != TK_DOUBLE)
        return 0;
    if (drag != NO_DRAG)                                /* a shape begun with Space, ended by the mouse */
        cancel_drag();
    if (in_view) {
        if (x >= 0 && y >= 0 && x < doc.w && y < doc.h) {
            cx = x;
            cy = y;
        }
        tool_begin(x, y, tkg_mouse.button != 1);
        return 1;
    }
    if (inside(r_tools)) {
        i = (tkg_mouse.y - r_tools.y) / tool_h();
        if (i < TOOLS) command(CMD_TOOL + i);
        if (i == TOOLS + 1) filled = !filled;
        return 1;
    }
    if (tkg_in(r_pal.x, r_pal.y, pal_cols * swatch, pal_rows() * swatch)) {
        i = (tkg_mouse.y - r_pal.y) / swatch * pal_cols + (tkg_mouse.x - r_pal.x) / swatch;
        if (i < doc.colours) {
            if (tkg_mouse.button == 1) ink = i;
            else ink2 = i;
            if (tkg_mouse.event == TK_DOUBLE && tkg_mouse.button == 1)
                cmd_edit_ink();
        }
        return 1;
    }
    if (r_strip.h && inside(r_strip)) {
        i = strip_first + (tkg_mouse.x - r_strip.x) / (strip_size + 2);
        if (i < doc.frames) {
            drop();
            doc.at = i;
        }
        return 1;
    }
    return 0;
}

static int key(int k)
{
    int step = k & TK_CTRL ? 8 : 1;
    note[0] = 0;
    if (playing) {                                      /* any key stops the film, and does nothing else */
        playing = 0;
        return 1;
    }
    if (k == TK_MOUSE)
        return mouse();
    switch (k & ~TK_CTRL) {
    case TK_LEFT: arrow(-step, 0); return 1;
    case TK_RIGHT: arrow(step, 0); return 1;
    case TK_UP: arrow(0, -step); return 1;
    case TK_DOWN: arrow(0, step); return 1;
    }
    if (k == TK_ESC) {
        if (drag != NO_DRAG) cancel_drag();
        else if (fl.on) {                               /* the piece goes back where it came from */
            piece_free(&fl.p);
            fl.on = sel.on = 0;
            undo_cancel(&doc);
        }
        else if (sel.on) sel.on = 0;
        else command(CMD_EXIT);
        return 1;
    }
    if (k == TK_ENTER) {
        drop();
        return 1;
    }
    if (k < 32 || k > 126)
        return 0;
    k = toupper(k);
    if (k >= '0' && k <= '9') {
        ink = k - '0';
        return 1;
    }
    switch (k) {
    case ' ': space(); break;
    case 'X':
        undo_remember(&doc);
        px_set(&doc, cx, cy, ink2);
        break;
    case 'F':
        undo_remember(&doc);
        if (flood(&doc, cx, cy, ink) == 0)
            undo_forget();
        break;
    case 'P':
        ink = px_get(&doc, cx, cy);
        break;
    case 'C': ink = (ink + 1) % doc.colours; break;
    case 'S': command(CMD_SAVE); break;
    case '+': case '=': command(CMD_ZOOM_IN); break;
    default: return 0;
    }
    return 1;
}

/* Called all the time while no key comes: the film, and the cursor
 * following the mouse over the picture. */
static void idle(void)
{
    static int last_x = -1, last_y = -1;
    int x, y;
    if (playing) {
        if (tkg_ms() >= play_next) {
            doc.at = (doc.at + 1) % doc.frames;
            play_next += (unsigned long)doc.ms;
            tkg_paint();
        }
        return;
    }
    if (at_mouse(&x, &y) && (tkg_mouse.x != last_x || tkg_mouse.y != last_y)) {
        last_x = tkg_mouse.x;
        last_y = tkg_mouse.y;
        if (x >= 0 && y >= 0 && x < doc.w && y < doc.h && (x != cx || y != cy) && drag == NO_DRAG) {
            cx = x;
            cy = y;
            tkg_paint();
        }
    }
}

/* ==== 8. main ================================================================== */

/* DP /EXPORT and DP /SHEET /EXPORT: make the header without the
 * editor, for a build script. Returns the program's exit code. */
static int batch_export(const char *file)
{
    char made[40];
    const char *e;
    FILE *f = fopen(file, "rb");
    if (!f) {
        printf("No %s\n", file);
        return 1;
    }
    fclose(f);
    if ((e = pic_load(&doc, file)) == NULL)
        e = pic_export(&doc, file, made);
    doc_free(&doc);
    if (e) {
        printf("%s\n", e);
        return 1;
    }
    printf("Made %s\n", made);
    return 0;
}

int main(int argc, char **argv)
{
    static const TKG_App app = { menus, keys, draw, command, key, idle };
    const char *file = "HERO.SPR", *e = NULL;
    int i, export_only = 0;
    tool = PEN;                                         /* (for the tests, which run main more than once) */
    ink = 9;
    ink2 = filled = ghost = 0;
    grid = 1;
    for (i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "/SHEET") || !strcmp(argv[i], "/sheet")) file = "SHEET.ANI";
        else if (!strcmp(argv[i], "/EXPORT") || !strcmp(argv[i], "/export")) export_only = 1;
        else if (argv[i][0] == '/' && argv[i][1] == '?') {
            puts("DOSDev Paint " PAINT_VERSION "\n"
                 "  DP                 edit HERO.SPR, the sprite of this folder\n"
                 "  DP /SHEET          edit SHEET.ANI, its four frames\n"
                 "  DP FILE            edit a .DPP, .PCX or .BMP picture\n"
                 "  DP [/SHEET | FILE] /EXPORT   only write the C header");
            return 0;
        } else file = argv[i];
    }
    if (export_only)
        return batch_export(file);
    /* A named picture that isn't there yet is begun, under that name. */
    if (file_kind(file) >= 0 && file_kind(file) != KIND_SPRITE && file_kind(file) != KIND_SHEET) {
        FILE *f = fopen(file, "rb");
        if (f) {
            fclose(f);
            e = open_path(file);
        } else if (doc_new(&doc, 32, 32) == 0) {
            fresh(file_base(file));
            doc.kind = file_kind(file);
        }
    } else
        e = open_path(file);
    if (e || !doc.frames) {
        printf("DP: %s\n", e ? e : "There isn't enough memory.");
        return 1;
    }
    if (tkg_init(&app, 0) != 0) {
        printf("DP: %s\n", tkg_error());
        return 1;
    }
    zoom_to_fit();
    tkg_run();
    tkg_done();
    /* Give back the memory. DOS would take it back anyway when the
     * program ends; done here so that the tests' memory checker, which
     * runs main many times, finds nothing left over. */
    end_drag();
    piece_free(&fl.p);
    piece_free(&clip);
    fl.on = sel.on = 0;
    undo_clear();
    doc_free(&doc);
    return tkg_exit_code();
}
