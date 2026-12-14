/* TKG.C - TK for graphics screens: everything that is the same on every
 * machine. TKG.H says what each call does; README.md beside it is the guide.
 *
 * Part of TK, the DOSDev Toolkit. Free for any use: see LICENSE.
 *
 * The rules this file keeps:
 *  G1 Nothing is drawn outside the frame buffer: every drawing call goes
 *     through tkg_fill or tkg_pixel, and they cut at the edges.
 *  G2 The pointer is never in the frame buffer for longer than tkg_show
 *     takes: it is drawn in, shown, and taken out again, so a program
 *     that reads its own pixels never finds a piece of arrow in them.
 *  G3 A dialog redraws the whole screen under itself each time round
 *     (tkg_paint's parts), then itself: there is no saved background to
 *     go stale, and the program's draw must be able to run at any time.
 *  G4 A menu, a dialog and a button act on TK_PRESS only, never on
 *     TK_DOUBLE: the second press of a double one was not meant for
 *     the box that the first one opened. (TK's rule.)
 */
#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "TKG.H"

/* ---- the screen ---------------------------------------------------------------- */

static unsigned buffer[640 * 480];
unsigned *tkg_pixels = buffer;
int tkg_w, tkg_h, tkg_cw = 8, tkg_ch = 16, tkg_bar = 24;
TKG_Mouse tkg_mouse;

static const TKG_App *app;
static int open_, running, exit_dos, is_small;
static const char *why = "";
static unsigned long started;
static char status[80];

/* ---- colours ------------------------------------------------------------------- */

/* Borland's sixteen, for a program started by hand. */
static unsigned theme[16] = {
    0x000000, 0x0000aa, 0x00aa00, 0x00aaaa, 0xaa0000, 0xaa00aa, 0xaa5500, 0xaaaaaa,
    0x555555, 0x5555ff, 0x55ff55, 0x55ffff, 0xff5555, 0xff55ff, 0xffff55, 0xffffff
};
/* Which of the sixteen each role is. */
static const unsigned char role_colour[TKG_ROLES] = {
    1, 15,          /* the desk: blue, white text */
    7, 0, 4,        /* the bar: grey, black text, red hot letters */
    2, 0,           /* the lit item: black on green */
    7, 0, 15,       /* a box: grey, black text, a white frame */
    1, 15,          /* a field: white on blue */
    14, 8           /* the focus: yellow; dim: dark grey */
};

unsigned tkg_theme(int n) { return theme[n & 15]; }
unsigned tkg_colour(int role) { return role >= 0 && role < TKG_ROLES ? theme[role_colour[role]] : 0; }

unsigned tkg_blend(unsigned a, unsigned b, int weight)
{
    unsigned out = 0;
    int shift;
    for (shift = 0; shift <= 16; shift += 8)
        out |= ((((a >> shift) & 255) * (8 - weight) + ((b >> shift) & 255) * weight) / 8) << shift;
    return out;
}

/* DOSDEV_PALETTE: sixteen colours as 96 hex digits, RRGGBB each. Anything
 * else leaves Borland's. */
static void theme_read(void)
{
    const char *s = getenv("DOSDEV_PALETTE");
    unsigned got[16] = { 0 };
    int i;
    if (!s || strlen(s) != 96)
        return;
    for (i = 0; i < 96; i++) {
        int c = toupper((unsigned char)s[i]);
        if (!isxdigit(c))
            return;
        got[i / 6] = got[i / 6] * 16 + (unsigned)(c <= '9' ? c - '0' : c - 'A' + 10);
    }
    memcpy(theme, got, sizeof theme);
}

/* ---- drawing ------------------------------------------------------------------- */

void tkg_pixel(int x, int y, unsigned colour)
{
    if (x >= 0 && x < tkg_w && y >= 0 && y < tkg_h)
        tkg_pixels[y * tkg_w + x] = colour;
}

void tkg_fill(int x, int y, int w, int h, unsigned colour)
{
    int i, j;
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > tkg_w) w = tkg_w - x;
    if (y + h > tkg_h) h = tkg_h - y;
    for (j = 0; j < h; j++)
        for (i = 0; i < w; i++)
            tkg_pixels[(y + j) * tkg_w + x + i] = colour;
}

void tkg_frame(int x, int y, int w, int h, unsigned colour)
{
    tkg_fill(x, y, w, 1, colour);
    tkg_fill(x, y + h - 1, w, 1, colour);
    tkg_fill(x, y, 1, h, colour);
    tkg_fill(x + w - 1, y, 1, h, colour);
}

/* Half as bright: what a shadow does to whatever is under it. */
static void darken(int x, int y, int w, int h)
{
    int i, j;
    for (j = y; j < y + h; j++)
        for (i = x; i < x + w; i++)
            if (i >= 0 && i < tkg_w && j >= 0 && j < tkg_h)
                tkg_pixels[j * tkg_w + i] = (tkg_pixels[j * tkg_w + i] >> 1) & 0x7f7f7f;
}

void tkg_shadow(int x, int y, int w, int h)
{
    int d = tkg_ch / 2;
    darken(x + w, y + d, d, h);
    darken(x + d, y + h, w - d, d);
}

static void glyph(int x, int y, int c, unsigned colour)
{
    const unsigned char *dots = tkg_plat_glyph(c & 255, tkg_ch);
    int row, col;
    for (row = 0; row < tkg_ch; row++)
        for (col = 0; col < 8; col++)
            if (dots[row] & (0x80 >> col))
                tkg_pixel(x + col, y + row, colour);
}

int tkg_text(int x, int y, const char *s, unsigned colour)
{
    for (; *s; s++, x += tkg_cw)
        glyph(x, y, (unsigned char)*s, colour);
    return x;
}

int tkg_text_fit(int x, int y, const char *s, unsigned colour, int w)
{
    int max = w / tkg_cw, n = (int)strlen(s), i;
    if (max < 1)
        return x;
    for (i = 0; i < n && i < max; i++)
        glyph(x + i * tkg_cw, y, n > max && i >= max - 2 ? '.' : (unsigned char)s[i], colour);
    return x + i * tkg_cw;
}

int tkg_hot(int x, int y, const char *s, unsigned colour, unsigned hot)
{
    int lit = 0;
    for (; *s; s++) {
        if (*s == '~') {
            lit = !lit;
            continue;
        }
        glyph(x, y, (unsigned char)*s, lit ? hot : colour);
        x += tkg_cw;
    }
    return x;
}

int tkg_text_w(const char *s)
{
    int n = 0;
    for (; *s; s++)
        n += *s != '~';
    return n * tkg_cw;
}

/* The letter between the tildes, as a capital; 0 if there is none. */
static int hot_letter(const char *s)
{
    const char *t = strchr(s, '~');
    return t && t[1] ? toupper((unsigned char)t[1]) : 0;
}

static int pad(void) { return (tkg_bar - tkg_ch) / 2; }    /* the space over a line of text in a row */

static void boxed(int x, int y, int w, int h, const char *title, unsigned edge)
{
    tkg_fill(x, y, w, h, tkg_colour(TKG_BOX));
    tkg_frame(x + 2, y + 2, w - 4, h - 4, edge);
    if (title && *title) {
        int tw = tkg_text_w(title) + 2 * tkg_cw, tx = x + (w - tw) / 2;
        tkg_fill(tx, y, tw, tkg_ch, tkg_colour(TKG_BOX));
        tkg_text_fit(tx + tkg_cw, y, title, tkg_colour(TKG_BOX_TEXT), w - 4 * tkg_cw);
    }
}

void tkg_box(int x, int y, int w, int h, const char *title)
{
    tkg_shadow(x, y, w, h);
    boxed(x, y, w, h, title, tkg_colour(TKG_FRAME));
}

void tkg_panel(int x, int y, int w, int h, const char *title, int focus)
{
    boxed(x, y, w, h, title, tkg_colour(focus ? TKG_FOCUS : TKG_FRAME));
}

void tkg_button(int x, int y, int w, const char *label, int focus)
{
    unsigned face = tkg_colour(focus ? TKG_SEL : TKG_BOX), ink = tkg_colour(focus ? TKG_SEL_TEXT : TKG_BOX_TEXT);
    tkg_fill(x, y, w, tkg_bar, face);
    tkg_frame(x, y, w, tkg_bar, tkg_colour(focus ? TKG_FOCUS : TKG_FRAME));
    tkg_hot(x + (w - tkg_text_w(label)) / 2, y + pad(), label, ink, focus ? ink : tkg_colour(TKG_HOT));
}

/* ---- the pointer, and showing -------------------------------------------------- */

/* X is the arrow's black edge, o its white inside. */
static const char *const arrow[16] = {
    "X          ", "XX         ", "XoX        ", "XooX       ", "XoooX      ", "XooooX     ",
    "XoooooX    ", "XooooooX   ", "XoooooooX  ", "XooooooooX ", "XoooooXXXXX", "XooXooX    ",
    "XoX XooX   ", "XX  XooX   ", "X    XooX  ", "     XXXX  "
};
static int has_mouse, buttons, shown_y = -1;

/* Rule G2: the arrow goes into the picture, the rows go to the screen,
 * and the arrow comes out again. */
static void show_rows(int y0, int y1)
{
    unsigned under[16][11];
    int mx = tkg_mouse.x, my = tkg_mouse.y, i, j;
    if (y0 < 0) y0 = 0;
    if (y1 > tkg_h) y1 = tkg_h;
    if (has_mouse)
        for (j = 0; j < 16; j++)
            for (i = 0; i < 11; i++) {
                int x = mx + i, y = my + j;
                if (x >= tkg_w || y >= tkg_h)
                    continue;
                under[j][i] = tkg_pixels[y * tkg_w + x];
                if (arrow[j][i] != ' ')
                    tkg_pixels[y * tkg_w + x] = arrow[j][i] == 'X' ? 0x000000 : 0xffffff;
            }
    tkg_plat_show(tkg_pixels, y0, y1);
    if (has_mouse)
        for (j = 0; j < 16; j++)
            for (i = 0; i < 11; i++)
                if (mx + i < tkg_w && my + j < tkg_h)
                    tkg_pixels[(my + j) * tkg_w + mx + i] = under[j][i];
    shown_y = my;
}

void tkg_show(void)
{
    if (open_)
        show_rows(0, tkg_h);
}

/* The mouse moved and nothing else changed: only the rows the arrow
 * was on and is on now need to go to the screen again. */
static void pointer_moved(void)
{
    int a = shown_y < tkg_mouse.y ? shown_y : tkg_mouse.y;
    int b = shown_y > tkg_mouse.y ? shown_y : tkg_mouse.y;
    show_rows(a, b + 16);
}

int tkg_in(int x, int y, int w, int h)
{
    return tkg_mouse.x >= x && tkg_mouse.x < x + w && tkg_mouse.y >= y && tkg_mouse.y < y + h;
}

/* ---- keys and the mouse -------------------------------------------------------- */

static int wheel_left, last_button, last_x, last_y;
static unsigned long last_press;

/* The next thing that happened, or TK_NONE. One button changes at a
 * time: if both went down together, the left one is told first and the
 * right one the next time round. */
int tkg_poll(void)
{
    int k = tkg_plat_key(), x, y, b, wheel, moved, changed;
    if (k != TK_NONE)
        return k;
    if (!tkg_plat_mouse(&x, &y, &b, &wheel)) {
        has_mouse = 0;
        return TK_NONE;
    }
    has_mouse = 1;
    moved = x != tkg_mouse.x || y != tkg_mouse.y;
    tkg_mouse.x = x;
    tkg_mouse.y = y;
    tkg_mouse.wheel = 0;
    wheel_left += wheel;
    changed = (b ^ buttons) & 3;
    if (changed) {
        int bit = changed & 1 ? 1 : 2;
        buttons ^= bit;
        tkg_mouse.button = bit;
        if (buttons & bit) {
            unsigned long now = tkg_plat_ms();
            int twice = last_button == bit && now - last_press < TK_DOUBLE_MS
                        && abs(x - last_x) < 4 && abs(y - last_y) < 4;
            tkg_mouse.event = twice ? TK_DOUBLE : TK_PRESS;
            last_button = twice ? 0 : bit;      /* a third press is a single one again */
            last_press = now;
            last_x = x;
            last_y = y;
        } else {
            tkg_mouse.event = TK_RELEASE;
        }
        if (moved)
            pointer_moved();
        return TK_MOUSE;
    }
    if (moved) {
        pointer_moved();
        if (buttons) {
            tkg_mouse.event = TK_DRAG;
            tkg_mouse.button = buttons & 1 ? 1 : 2;
            return TK_MOUSE;
        }
    }
    if (wheel_left) {
        tkg_mouse.event = TK_WHEEL;
        tkg_mouse.wheel = wheel_left > 0 ? 1 : -1;
        wheel_left -= tkg_mouse.wheel;
        return TK_MOUSE;
    }
    return TK_NONE;
}

int tkg_key(void)
{
    int k;
    while ((k = tkg_poll()) == TK_NONE)
        tkg_plat_idle();
    return k;
}

void tkg_keys_drop(void)
{
    while (tkg_poll() != TK_NONE) {}
    wheel_left = 0;
}

static int pressed(void) { return tkg_mouse.event == TK_PRESS && tkg_mouse.button == 1; }

/* ---- the bar, the key row, the menus ------------------------------------------- */

#define MENUS 12
static int menu_x[MENUS + 1], nmenus;          /* where each title starts; one more for the end */
static struct { int x, w, key; } key_spots[16];
static int nkey_spots;

static void bar_draw(int lit)
{
    int x = tkg_cw, m;
    tkg_fill(0, 0, tkg_w, tkg_bar, tkg_colour(TKG_BAR));
    nmenus = 0;
    if (!app || !app->menus)
        return;
    for (m = 0; app->menus[m].title && m < MENUS; m++) {
        int w = tkg_text_w(app->menus[m].title) + 2 * tkg_cw;
        menu_x[m] = x;
        if (m == lit)
            tkg_fill(x, 0, w, tkg_bar, tkg_colour(TKG_SEL));
        tkg_hot(x + tkg_cw, pad(), app->menus[m].title, tkg_colour(m == lit ? TKG_SEL_TEXT : TKG_BAR_TEXT),
                tkg_colour(m == lit ? TKG_SEL_TEXT : TKG_HOT));
        x += w;
    }
    menu_x[m] = x;
    nmenus = m;
}

static void keys_draw(void)
{
    int y = tkg_h - tkg_bar, x = tkg_cw, i, room = tkg_w - tkg_cw;
    tkg_fill(0, y, tkg_w, tkg_bar, tkg_colour(TKG_BAR));
    if (status[0]) {
        room -= tkg_text_w(status) + tkg_cw;
        tkg_text(room + tkg_cw, y + pad(), status, tkg_colour(TKG_BAR_TEXT));
    }
    nkey_spots = 0;
    if (!app || !app->keys)
        return;
    for (i = 0; app->keys[i].text && nkey_spots < 16; i++) {
        const char *t = app->keys[i].text, *sp = strchr(t, ' ');
        int w = tkg_text_w(t) + 2 * tkg_cw, n = sp ? (int)(sp - t) : (int)strlen(t), j;
        if (app->keys[i].shown && !app->keys[i].shown())
            continue;
        if (x + w > room)
            break;                      /* items that don't fit are left out */
        for (j = 0; t[j]; j++)          /* the key's name in the hot colour, the rest plain */
            glyph(x + j * tkg_cw, y + pad(), (unsigned char)t[j], tkg_colour(j < n ? TKG_HOT : TKG_BAR_TEXT));
        key_spots[nkey_spots].x = x;
        key_spots[nkey_spots].w = w - tkg_cw;
        key_spots[nkey_spots++].key = app->keys[i].key;
        x += w;
    }
}

void tkg_client(int *x, int *y, int *w, int *h)
{
    if (x) *x = 0;
    if (y) *y = tkg_bar;
    if (w) *w = tkg_w;
    if (h) *h = tkg_h - 2 * tkg_bar;
}

/* Everything but the last step, showing: what a dialog draws over. */
static void paint_parts(int lit_menu)
{
    tkg_fill(0, tkg_bar, tkg_w, tkg_h - 2 * tkg_bar, tkg_colour(TKG_DESK));
    if (app && app->draw)
        app->draw();
    bar_draw(lit_menu);
    keys_draw();
}

void tkg_paint(void)
{
    if (!open_)
        return;
    paint_parts(-1);
    tkg_show();
}

void tkg_status(const char *text)
{
    snprintf(status, sizeof status, "%s", text ? text : "");
}

/* A menu's items as they are now: its table, or what build makes, less
 * the ones whose shown says 0. Returns how many. */
static int menu_items(const TK_Menu *m, TK_Item *out)
{
    static TK_Item built[TK_MENU_MAX];
    const TK_Item *from = m->items;
    int n = 0, count = 0, i;
    if (m->build) {
        count = m->build(built, TK_MENU_MAX);
        from = built;
    } else if (from) {
        while (from[count].cmd != -1)
            count++;
    }
    for (i = 0; i < count && n < TK_MENU_MAX; i++)
        if (!from[i].label || !from[i].shown || from[i].shown(from[i].cmd))
            out[n++] = from[i];
    while (n > 0 && !out[n - 1].label)
        n--;                            /* no line at the very end */
    return n;
}

static void run_command(int cmd)
{
    exit_dos = (cmd & TK_EXIT_DOS) != 0;
    if (app && app->command)
        app->command(cmd & ~TK_EXIT_DOS);
    if (running)
        exit_dos = 0;                   /* it didn't leave: forget which exit was chosen */
}

/* A menu pulled down, from menu m. Returns the command chosen, or 0. */
static int menu_loop(int m)
{
    TK_Item items[TK_MENU_MAX];
    int sel = 0, line = tkg_bar / 2, i;
    if (nmenus < 1)
        return 0;
    for (;;) {
        const TK_Menu *menu = &app->menus[m];
        int n = menu_items(menu, items), w = 0, kw = 0, h = 8, x = menu_x[m], y = tkg_bar, yy, k, step = 0;
        int tick = 2 * tkg_cw;
        for (i = 0; i < n; i++)
            if (items[i].label) {
                int lw = tkg_text_w(items[i].label), k2 = items[i].keys ? tkg_text_w(items[i].keys) : 0;
                if (lw > w) w = lw;
                if (k2 > kw) kw = k2;
                h += tkg_bar;
            } else {
                h += line;
            }
        w += tick + (kw ? kw + 3 * tkg_cw : tkg_cw) + 8;
        if (x + w > tkg_w)
            x = tkg_w - w;
        while (n && sel < n && !items[sel].label)
            sel++;
        if (sel >= n)
            sel = 0;
        paint_parts(m);
        tkg_shadow(x, y, w, h);
        tkg_fill(x, y, w, h, tkg_colour(TKG_BAR));
        tkg_frame(x + 2, y + 2, w - 4, h - 4, tkg_colour(TKG_BAR_TEXT));
        for (i = 0, yy = y + 4; i < n; i++) {
            if (!items[i].label) {
                tkg_fill(x + 2, yy + line / 2, w - 4, 1, tkg_colour(TKG_BAR_TEXT));
                yy += line;
                continue;
            }
            if (i == sel)
                tkg_fill(x + 4, yy, w - 8, tkg_bar, tkg_colour(TKG_SEL));
            if (items[i].ticked && items[i].ticked(items[i].cmd))
                glyph(x + 6, yy + pad(), 0xFB, tkg_colour(i == sel ? TKG_SEL_TEXT : TKG_BAR_TEXT));
            tkg_hot(x + 4 + tick, yy + pad(), items[i].label, tkg_colour(i == sel ? TKG_SEL_TEXT : TKG_BAR_TEXT),
                    tkg_colour(i == sel ? TKG_SEL_TEXT : TKG_HOT));
            if (items[i].keys)
                tkg_text(x + w - 4 - tkg_cw - tkg_text_w(items[i].keys), yy + pad(), items[i].keys,
                         tkg_colour(i == sel ? TKG_SEL_TEXT : TKG_BAR_TEXT));
            yy += tkg_bar;
        }
        tkg_show();
        k = tkg_key();
        if (k == TK_MOUSE) {
            if (!pressed())
                continue;
            if (tkg_mouse.y < tkg_bar) {                /* another title, or this one again: closes */
                for (i = 0; i < nmenus; i++)
                    if (tkg_mouse.x >= menu_x[i] && tkg_mouse.x < menu_x[i + 1])
                        break;
                if (i == nmenus || i == m)
                    return 0;
                m = i;
                sel = 0;
                continue;
            }
            if (!tkg_in(x, y, w, h))
                return 0;
            for (i = 0, yy = y + 4; i < n; i++) {
                int ih = items[i].label ? tkg_bar : line;
                if (items[i].label && tkg_mouse.y >= yy && tkg_mouse.y < yy + ih)
                    return items[i].cmd;
                yy += ih;
            }
            continue;
        }
        if (k == TK_ESC || k == TK_F10)
            return 0;
        if (k == TK_ENTER)
            return n ? items[sel].cmd : 0;
        if (k == TK_LEFT || k == TK_RIGHT) {
            m = (m + (k == TK_LEFT ? nmenus - 1 : 1)) % nmenus;
            sel = 0;
            continue;
        }
        if (k == TK_DOWN) step = 1;
        if (k == TK_UP) step = -1;
        if (k == TK_HOME) { sel = n - 1; step = 1; }
        if (k == TK_END) { sel = 0; step = -1; }
        if (step && n) {
            do
                sel = (sel + step + n) % n;
            while (!items[sel].label);
            continue;
        }
        if (k > 32 && k < 127)
            for (i = 0; i < n; i++)
                if (items[i].label && hot_letter(items[i].label) == toupper(k))
                    return items[i].cmd;
    }
}

/* The command of the item whose key this is, or 0. A plain letter
 * counts in either case: an item whose key is 'G' answers g as well,
 * so Caps Lock doesn't matter. */
static int key_command(int k)
{
    int m, i;
    if (k >= 'a' && k <= 'z')
        k = toupper(k);
    if (!app || !app->menus)
        return 0;
    for (m = 0; app->menus[m].title; m++) {
        const TK_Item *it = app->menus[m].items;
        for (i = 0; it && it[i].cmd != -1; i++)
            if (it[i].label && it[i].key == k && (!it[i].shown || it[i].shown(it[i].cmd)))
                return it[i].cmd;
    }
    return 0;
}

static void handle(int k)
{
    int m = -1, i, cmd;
    if (k == TK_MOUSE && pressed()) {
        if (tkg_mouse.y < tkg_bar) {
            for (i = 0; i < nmenus; i++)
                if (tkg_mouse.x >= menu_x[i] && tkg_mouse.x < menu_x[i + 1])
                    m = i;
            if (m < 0)
                return;
        } else if (tkg_mouse.y >= tkg_h - tkg_bar) {
            for (i = 0; i < nkey_spots; i++)
                if (tkg_mouse.x >= key_spots[i].x && tkg_mouse.x < key_spots[i].x + key_spots[i].w) {
                    handle(key_spots[i].key);
                    return;
                }
            return;
        }
    }
    if (k == TK_F10 && nmenus)
        m = 0;
    if ((k & TK_ALT) && TK_KBASE(k) > 32 && TK_KBASE(k) < 127 && !(k & (TK_CTRL | TK_SHIFT)))
        for (i = 0; i < nmenus; i++)
            if (hot_letter(app->menus[i].title) == TK_KBASE(k))
                m = i;
    if (m >= 0) {
        if ((cmd = menu_loop(m)) != 0)
            run_command(cmd);
        return;
    }
    if (k != TK_MOUSE && (cmd = key_command(k)) != 0) {
        run_command(cmd);
        return;
    }
    if (app && app->key)
        app->key(k);
}

/* ---- the program's life --------------------------------------------------------- */

static void metrics(void)
{
    is_small = tkg_w < 640;
    tkg_ch = is_small ? 8 : 16;
    tkg_bar = is_small ? 12 : 24;
}

int tkg_init(const TKG_App *a, int small)
{
    static int registered;
    if (open_)
        return 0;
    why = tkg_plat_open(small, &tkg_w, &tkg_h);
    if (why && !small)
        why = tkg_plat_open(1, &tkg_w, &tkg_h);         /* no true colour: the small screen */
    if (why)
        return -1;
    why = "";
    app = a;
    open_ = running = 1;
    exit_dos = 0;
    status[0] = 0;
    metrics();
    theme_read();
    started = tkg_plat_ms();
    tkg_mouse.x = tkg_w / 2;
    tkg_mouse.y = tkg_h / 2;
    if (!registered) {
        registered = 1;
        atexit(tkg_done);               /* a program that calls exit() still gives the screen back */
    }
    return 0;
}

const char *tkg_error(void) { return why; }

void tkg_done(void)
{
    if (open_)
        tkg_plat_close();
    open_ = 0;
}

int tkg_set_size(int small)
{
    int w, h;
    const char *e;
    if (!open_ || small == is_small)
        return 0;
    tkg_plat_close();
    e = tkg_plat_open(small, &w, &h);
    if (e) {                            /* not to be had: back to the size it was */
        tkg_plat_open(is_small, &tkg_w, &tkg_h);
        return -1;
    }
    tkg_w = w;
    tkg_h = h;
    metrics();
    return 0;
}

int tkg_run(void)
{
    while (running) {
        int k;
        tkg_paint();
        if (app && app->idle) {
            while ((k = tkg_poll()) == TK_NONE && running) {
                app->idle();
                tkg_plat_idle();
            }
            if (k == TK_NONE)
                continue;
        } else {
            k = tkg_key();
        }
        handle(k);
    }
    return 0;
}

void tkg_quit(void) { running = 0; }
unsigned long tkg_ms(void) { return tkg_plat_ms() - started; }

int tkg_host_back(void)
{
    const char *s = getenv("DOSDEV_BACK");
    return s && !strcmp(s, "1");
}
int tkg_exit_back_shown(int cmd) { (void)cmd; return tkg_host_back(); }
int tkg_exit_plain_shown(int cmd) { (void)cmd; return !tkg_host_back(); }
int tkg_exit_code(void) { return tkg_host_back() && !exit_dos ? 100 : 0; }

/* ---- dialogs -------------------------------------------------------------------- */

#define LINES 14
#define LINE_MAX 64

/* Cut text into lines of at most max characters, at spaces and at '\n'.
 * Returns how many lines (LINES at most; the rest is left out). */
static int wrap(const char *text, int max, char lines[LINES][LINE_MAX + 1])
{
    int n = 0;
    if (max > LINE_MAX)
        max = LINE_MAX;
    while (*text && n < LINES) {
        int len = 0, cut = -1;
        while (text[len] && text[len] != '\n' && len < max) {
            if (text[len] == ' ')
                cut = len;
            len++;
        }
        if (text[len] && text[len] != '\n' && cut > 0)
            len = cut;                  /* too long: back to the last space */
        memcpy(lines[n], text, (size_t)len);
        lines[n++][len] = 0;
        text += len;
        while (*text == ' ')
            text++;
        if (*text == '\n')
            text++;
    }
    return n;
}

/* Where a box of w by h goes: the middle of the screen. */
static void centre(int w, int h, int *x, int *y)
{
    *x = (tkg_w - w) / 2;
    *y = (tkg_h - h) / 2;
    if (*x < 0) *x = 0;
    if (*y < 0) *y = 0;
}

/* A dialog of the program's own: rule G3's first half, for anyone. */
void tkg_dialog(int w, int h, const char *title, int *x, int *y)
{
    centre(w, h, x, y);
    paint_parts(-1);
    tkg_box(*x, *y, w, h, title);
}

int tkg_ask(const char *title, const char *text, const char *buttons, int def)
{
    char lines[LINES][LINE_MAX + 1], label[8][24];
    int nlines = wrap(text, (tkg_w - 6 * tkg_cw) / tkg_cw - 4, lines), nb = 0, i;
    int bw = 0, w = tkg_text_w(title) + 6 * tkg_cw, h, x, y, by, bx;
    const char *p = buttons;
    while (*p && nb < 8) {
        int len = (int)strcspn(p, "|");
        snprintf(label[nb], sizeof label[nb], "%.*s", len > 23 ? 23 : len, p);
        if (tkg_text_w(label[nb]) > bw)
            bw = tkg_text_w(label[nb]);
        nb++;
        p += len + (p[len] == '|');
    }
    if (nb < 1)
        return -1;
    bw += 3 * tkg_cw;
    for (i = 0; i < nlines; i++)
        if (tkg_text_w(lines[i]) + 4 * tkg_cw > w)
            w = tkg_text_w(lines[i]) + 4 * tkg_cw;
    if (nb * (bw + tkg_cw) + 3 * tkg_cw > w)
        w = nb * (bw + tkg_cw) + 3 * tkg_cw;
    h = (nlines + 1) * tkg_ch + 2 * tkg_bar + tkg_ch;
    if (def < 0 || def >= nb)
        def = 0;
    for (;;) {
        int k;
        centre(w, h, &x, &y);
        paint_parts(-1);
        tkg_box(x, y, w, h, title);
        for (i = 0; i < nlines; i++)
            tkg_text(x + 2 * tkg_cw, y + tkg_ch + tkg_ch / 2 + i * tkg_ch, lines[i], tkg_colour(TKG_BOX_TEXT));
        by = y + h - tkg_bar - tkg_ch;
        bx = x + (w - nb * (bw + tkg_cw) + tkg_cw) / 2;
        for (i = 0; i < nb; i++)
            tkg_button(bx + i * (bw + tkg_cw), by, bw, label[i], i == def);
        tkg_show();
        k = tkg_key();
        if (k == TK_MOUSE) {
            if (pressed())                              /* rule G4 */
                for (i = 0; i < nb; i++)
                    if (tkg_in(bx + i * (bw + tkg_cw), by, bw, tkg_bar))
                        return i;
            continue;
        }
        if (k == TK_ESC) return -1;
        if (k == TK_ENTER || k == ' ') return def;
        if (k == TK_LEFT || k == (TK_SHIFT | TK_TAB)) def = (def + nb - 1) % nb;
        if (k == TK_RIGHT || k == TK_TAB) def = (def + 1) % nb;
        if (TK_KBASE(k) > 32 && TK_KBASE(k) < 127 && !(k & TK_CTRL))
            for (i = 0; i < nb; i++)
                if (hot_letter(label[i]) == toupper(TK_KBASE(k)))
                    return i;
    }
}

int tkg_message(const char *title, const char *text)
{
    tkg_ask(title, text, "~O~K", 0);
    return 0;
}

/* A line being typed: the text, where the cursor is, and whether the
 * next character typed replaces everything (true until the first key). */
typedef struct { char *buf; int max, at, fresh; } Field;

static void field_draw(const Field *f, int x, int y, int w, int focus)
{
    int room = (w - tkg_cw) / tkg_cw, len = (int)strlen(f->buf), from = f->at >= room ? f->at - room + 1 : 0;
    char part[128];
    tkg_fill(x, y, w, tkg_bar, tkg_colour(TKG_FIELD));
    tkg_frame(x, y, w, tkg_bar, tkg_colour(focus ? TKG_FOCUS : TKG_FRAME));
    snprintf(part, sizeof part, "%.*s", room < 127 ? room : 127, f->buf + (from < len ? from : len));
    tkg_text(x + tkg_cw / 2, y + pad(), part, tkg_colour(TKG_FIELD_TEXT));
    if (focus)                                          /* the cursor: a bar under the next place */
        tkg_fill(x + tkg_cw / 2 + (f->at - from) * tkg_cw, y + pad() + tkg_ch - 2, tkg_cw, 2,
                 tkg_colour(TKG_FOCUS));
}

/* Returns 1 if the key was one for the field. */
static int field_key(Field *f, int k)
{
    int len = (int)strlen(f->buf);
    if (k >= 32 && k < 256) {
        if (f->fresh)
            f->buf[len = f->at = 0] = 0;
        f->fresh = 0;
        if (len < f->max - 1) {
            memmove(f->buf + f->at + 1, f->buf + f->at, (size_t)(len - f->at + 1));
            f->buf[f->at++] = (char)k;
        }
        return 1;
    }
    switch (k) {
    case TK_LEFT:  if (f->at > 0) f->at--; break;
    case TK_RIGHT: if (f->at < len) f->at++; break;
    case TK_HOME:  f->at = 0; break;
    case TK_END:   f->at = len; break;
    case TK_BACKSPACE:
        if (f->at > 0) {
            memmove(f->buf + f->at - 1, f->buf + f->at, (size_t)(len - f->at + 1));
            f->at--;
        }
        break;
    case TK_DEL:
        if (f->at < len)
            memmove(f->buf + f->at, f->buf + f->at + 1, (size_t)(len - f->at));
        break;
    default:
        return 0;
    }
    f->fresh = 0;
    return 1;
}

int tkg_input(const char *title, const char *label, char *buf, int max)
{
    Field f = { buf, max, 0, 1 };
    int w = tkg_w < 400 ? tkg_w - 4 * tkg_cw : 44 * tkg_cw, h = 3 * tkg_bar + 3 * tkg_ch, x, y, bw = 10 * tkg_cw;
    if (max < 1)
        return -1;
    f.at = (int)strlen(buf);
    for (;;) {
        int k, by, bx;
        centre(w, h, &x, &y);
        paint_parts(-1);
        tkg_box(x, y, w, h, title);
        tkg_text_fit(x + 2 * tkg_cw, y + tkg_ch + tkg_ch / 2, label, tkg_colour(TKG_BOX_TEXT), w - 4 * tkg_cw);
        field_draw(&f, x + 2 * tkg_cw, y + 3 * tkg_ch, w - 4 * tkg_cw, 1);
        by = y + h - tkg_bar - tkg_ch;
        bx = x + w / 2 - bw - tkg_cw / 2;
        tkg_button(bx, by, bw, "OK", 0);
        tkg_button(bx + bw + tkg_cw, by, bw, "Cancel", 0);
        tkg_show();
        k = tkg_key();
        if (k == TK_MOUSE) {
            if (pressed() && tkg_in(bx, by, bw, tkg_bar)) return 0;
            if (pressed() && tkg_in(bx + bw + tkg_cw, by, bw, tkg_bar)) return -1;
            continue;
        }
        if (k == TK_ENTER) return 0;
        if (k == TK_ESC) return -1;
        field_key(&f, k);
    }
}

/* A list: n items, the lit one, the first one shown, and how many fit. */
typedef struct { int n, sel, top, rows; } List;

static void list_draw(const List *l, const char *const *items, int x, int y, int w, int focus)
{
    int i;
    tkg_fill(x, y, w, l->rows * tkg_bar + 4, tkg_colour(TKG_FIELD));
    tkg_frame(x, y, w, l->rows * tkg_bar + 4, tkg_colour(focus ? TKG_FOCUS : TKG_FRAME));
    for (i = 0; i < l->rows && l->top + i < l->n; i++) {
        int it = l->top + i, lit = it == l->sel;
        if (lit)
            tkg_fill(x + 2, y + 2 + i * tkg_bar, w - 4, tkg_bar, tkg_colour(TKG_SEL));
        tkg_text_fit(x + tkg_cw, y + 2 + i * tkg_bar + pad(), items[it],
                     tkg_colour(lit ? TKG_SEL_TEXT : TKG_FIELD_TEXT), w - 2 * tkg_cw);
    }
    if (l->n > l->rows) {                               /* a mark at the right: where in the list this is */
        int track = l->rows * tkg_bar, size = track * l->rows / l->n, at = track * l->top / l->n;
        tkg_fill(x + w - 5, y + 2 + at, 3, size < 4 ? 4 : size, tkg_colour(TKG_FRAME));
    }
}

/* Returns 1 if the key moved the list; 2 if a press chose an item. */
static int list_key(List *l, int k, int x, int y, int w)
{
    int was = l->sel, used = 1;
    if (k == TK_MOUSE) {
        if (tkg_mouse.event == TK_WHEEL && tkg_in(x, y, w, l->rows * tkg_bar + 4))
            l->sel += 3 * tkg_mouse.wheel;
        else if (pressed() && tkg_in(x, y + 2, w, l->rows * tkg_bar)) {
            int it = l->top + (tkg_mouse.y - y - 2) / tkg_bar;
            if (it < l->n) {
                l->sel = it;
                return 2;
            }
            return 0;
        } else
            return 0;
    } else if (k == TK_UP) l->sel--;
    else if (k == TK_DOWN) l->sel++;
    else if (k == TK_PGUP) l->sel -= l->rows;
    else if (k == TK_PGDN) l->sel += l->rows;
    else if (k == TK_HOME) l->sel = 0;
    else if (k == TK_END) l->sel = l->n - 1;
    else used = 0;
    if (l->sel >= l->n) l->sel = l->n - 1;
    if (l->sel < 0) l->sel = 0;
    if (l->sel < l->top) l->top = l->sel;
    if (l->sel >= l->top + l->rows) l->top = l->sel - l->rows + 1;
    (void)was;
    return used;
}

int tkg_pick(const char *title, const char *const *items, int n, int sel)
{
    List l = { n, sel < 0 || sel >= n ? 0 : sel, 0, 0 };
    int w = tkg_text_w(title) + 6 * tkg_cw, x, y, h, i, max_rows = (tkg_h - 6 * tkg_bar) / tkg_bar;
    if (n < 1)
        return -1;
    for (i = 0; i < n; i++)
        if (tkg_text_w(items[i]) + 6 * tkg_cw > w)
            w = tkg_text_w(items[i]) + 6 * tkg_cw;
    if (w > tkg_w - 2 * tkg_cw)
        w = tkg_w - 2 * tkg_cw;
    l.rows = n < max_rows ? n : max_rows;
    h = l.rows * tkg_bar + 4 + 2 * tkg_ch + tkg_ch / 2;
    list_key(&l, TK_NONE, 0, 0, 0);                     /* brings sel into view */
    for (;;) {
        int k, r, lx, ly;
        centre(w, h, &x, &y);
        lx = x + 2 * tkg_cw;
        ly = y + tkg_ch + tkg_ch / 2;
        paint_parts(-1);
        tkg_box(x, y, w, h, title);
        list_draw(&l, items, lx, ly, w - 4 * tkg_cw, 1);
        tkg_show();
        k = tkg_key();
        r = list_key(&l, k, lx, ly, w - 4 * tkg_cw);
        if (r == 2 || k == TK_ENTER) return l.sel;
        if (k == TK_ESC) return -1;
        if (k == TK_MOUSE && pressed() && !tkg_in(x, y, w, h)) return -1;
        if (!r && k > 32 && k < 127)                    /* a letter: the next item starting with it */
            for (i = 1; i <= n; i++) {
                int it = (l.sel + i) % n;
                if (toupper((unsigned char)items[it][0]) == toupper(k)) {
                    l.sel = it;
                    list_key(&l, TK_NONE, 0, 0, 0);
                    break;
                }
            }
    }
}

/* ---- the file dialog ------------------------------------------------------------ */

#if defined(__DJGPP__) || defined(__MSDOS__)
#define SEP '\\'
#else
#define SEP '/'
#endif
#define FILES 400
#define NAME 64

/* On DOS, names look as DOS shows them: capitals, and \ between
 * folders. (DJGPP's library hands them over in small letters with /,
 * the way Unix programs expect.) Elsewhere they are left alone. */
static void dos_look(char *s)
{
#ifdef __DJGPP__
    for (; *s; s++)
        *s = *s == '/' ? '\\' : (char)toupper((unsigned char)*s);
#else
    (void)s;
#endif
}

static int is_sep(int c) { return c == '\\' || c == '/'; }

static int is_dir(const char *path)
{
    struct stat st;
    return stat(path, &st) == 0 && S_ISDIR(st.st_mode);
}

/* "D:\" and "/" have nothing above them. */
static int is_root(const char *dir)
{
    size_t n = strlen(dir);
    return n == 0 || (n == 1 && is_sep(dir[0])) || (n == 3 && dir[1] == ':' && is_sep(dir[2]));
}

static void join(const char *dir, const char *name, char *out)
{
    size_t n = strlen(dir);
    if (name[0] && (is_sep(name[0]) || name[1] == ':'))
        snprintf(out, TK_PATH, "%s", name);             /* a whole path already */
    else
        snprintf(out, TK_PATH, "%s%s%s", dir, n && !is_sep(dir[n - 1]) ? (char[]){ SEP, 0 } : "", name);
}

static void parent(char *dir)
{
    size_t n = strlen(dir);
    if (is_root(dir))
        return;
    while (n > 0 && !is_sep(dir[n - 1]))
        n--;
    if (n > 1 && !(n == 3 && dir[1] == ':'))
        n--;                            /* drop the separator too, but keep a root's */
    dir[n] = 0;
}

/* The part of a path after its last separator. */
static const char *base_name(const char *path)
{
    const char *p = path + strlen(path);
    while (p > path && !is_sep(p[-1]) && p[-1] != ':')
        p--;
    return p;
}

/* Does the name end in one of the kinds ("BMP;PCX")? NULL takes all. */
static int kind_ok(const char *name, const char *kinds)
{
    const char *dot = strrchr(name, '.'), *p = kinds;
    if (!kinds || !*kinds)
        return 1;
    if (!dot)
        return 0;
    while (*p) {
        size_t len = strcspn(p, ";"), i;
        for (i = 0; i < len && dot[1 + i]; i++)
            if (toupper((unsigned char)dot[1 + i]) != toupper((unsigned char)p[i]))
                break;
        if (i == len && !dot[1 + len])
            return 1;
        p += len + (p[len] == ';');
    }
    return 0;
}

static int by_name(const void *a, const void *b)
{
    const char *x = a, *y = b;
    if ((x[0] == '[') != (y[0] == '['))
        return x[0] == '[' ? -1 : 1;                    /* folders first */
    return strcmp(x, y);
}

/* The folder's folders (as "[NAME]") and its files of the right kinds. */
static int read_dir(const char *dir, const char *kinds, char names[FILES][NAME])
{
    DIR *d = opendir(dir[0] ? dir : ".");
    struct dirent *e;
    char path[TK_PATH];
    int n = 0, i;
    if (!is_root(dir))
        strcpy(names[n++], "[..]");
    while (d && (e = readdir(d)) != NULL && n < FILES) {
        if (e->d_name[0] == '.' || strlen(e->d_name) > NAME - 3)
            continue;
        join(dir, e->d_name, path);
        if (is_dir(path))
            snprintf(names[n++], NAME, "[%.60s]", e->d_name);
        else if (kind_ok(e->d_name, kinds))
            snprintf(names[n++], NAME, "%.62s", e->d_name);
    }
    if (d)
        closedir(d);
    for (i = 0; i < n; i++)
        dos_look(names[i]);
    qsort(names, (size_t)n, NAME, by_name);
    return n;
}

int tkg_pick_file(const char *title, const char *dir_in, const char *kinds, char *out, int save)
{
    static char names[FILES][NAME];
    static const char *items[FILES];
    char dir[TK_PATH], typed[TK_PATH], path[TK_PATH];
    Field f = { typed, NAME, 0, 1 };
    List l = { 0, 0, 0, 0 };
    int focus = save ? 0 : 1, reread = 1, i;
    int w = tkg_w < 400 ? tkg_w - 2 * tkg_cw : 52 * tkg_cw, h, x, y;
    /* The folder: the one asked for; or the one the name offered is in,
     * when it comes with a path; or the current one. */
    if (dir_in && *dir_in)
        snprintf(dir, sizeof dir, "%s", dir_in);
    else if (out && base_name(out) > out) {
        snprintf(dir, sizeof dir, "%.*s", (int)(base_name(out) - out), out);
        if (!is_root(dir))
            dir[strlen(dir) - 1] = 0;
    } else if (!getcwd(dir, sizeof dir))
        strcpy(dir, ".");
    dos_look(dir);
    snprintf(typed, NAME, "%.*s", NAME - 1, out ? base_name(out) : "");
    f.at = (int)strlen(typed);
    l.rows = (tkg_h - 6 * tkg_bar - 4 * tkg_ch) / tkg_bar;
    h = l.rows * tkg_bar + 4 + 3 * tkg_bar + 3 * tkg_ch;
    for (i = 0; i < FILES; i++)
        items[i] = names[i];
    for (;;) {
        int k, r, lx, ly, lw, by, bw = 10 * tkg_cw;
        if (reread) {
            l.n = read_dir(dir, kinds, names);
            l.sel = l.top = 0;
            reread = 0;
        }
        centre(w, h, &x, &y);
        lx = x + 2 * tkg_cw;
        lw = w - 4 * tkg_cw;
        paint_parts(-1);
        tkg_box(x, y, w, h, title);
        tkg_text_fit(lx, y + tkg_ch + 2, dir, tkg_colour(TKG_BOX_TEXT), lw);
        field_draw(&f, lx, y + 2 * tkg_ch + 6, lw, focus == 0);
        ly = y + 2 * tkg_ch + 6 + tkg_bar + tkg_ch / 2;
        list_draw(&l, items, lx, ly, lw, focus == 1);
        by = y + h - tkg_bar - tkg_ch;
        tkg_button(x + w / 2 - bw - tkg_cw / 2, by, bw, save ? "Save" : "Open", 0);
        tkg_button(x + w / 2 + tkg_cw / 2, by, bw, "Cancel", 0);
        tkg_show();
        k = tkg_key();
        if (k == TK_ESC)
            return -1;
        if (k == TK_TAB || k == (TK_SHIFT | TK_TAB)) {
            focus = !focus;
            continue;
        }
        if (k == TK_MOUSE && pressed()) {
            if (tkg_in(x + w / 2 + tkg_cw / 2, by, bw, tkg_bar)) return -1;
            if (tkg_in(x + w / 2 - bw - tkg_cw / 2, by, bw, tkg_bar)) k = TK_ENTER;
            else if (tkg_in(lx, y + 2 * tkg_ch + 6, lw, tkg_bar)) focus = 0;
            else if (tkg_in(lx, ly, lw, l.rows * tkg_bar + 4)) focus = 1;
        }
        r = 0;
        if (focus == 1 || k == TK_MOUSE)
            r = list_key(&l, k, lx, ly, lw);
        if (r && l.n && names[l.sel][0] != '[') {       /* a file lit: its name is what is offered */
            snprintf(typed, NAME, "%s", names[l.sel]);
            f.at = (int)strlen(typed);
            f.fresh = 1;
        }
        if (focus == 0 && k != TK_ENTER && k != TK_MOUSE) {
            field_key(&f, k);
            continue;
        }
        if (focus == 1 && !r && k > 32 && k < 127) {    /* a letter: the next name starting with it */
            for (i = 1; i <= l.n; i++) {
                int it = (l.sel + i) % l.n;
                const char *nm = names[it] + (names[it][0] == '[');
                if (toupper((unsigned char)nm[0]) == toupper(k)) {
                    l.sel = it;
                    list_key(&l, TK_NONE, 0, 0, 0);
                    break;
                }
            }
            continue;
        }
        if (k != TK_ENTER && r != 2)
            continue;
        /* Enter, or a press on a name. A folder in the list is gone into. */
        if ((focus == 1 || r == 2) && l.n && names[l.sel][0] == '[') {
            if (!strcmp(names[l.sel], "[..]"))
                parent(dir);
            else {
                char name[NAME];
                snprintf(name, sizeof name, "%.*s", (int)strlen(names[l.sel]) - 2, names[l.sel] + 1);
                join(dir, name, path);
                snprintf(dir, sizeof dir, "%s", path);
            }
            reread = 1;
            continue;
        }
        if (!typed[0])
            continue;
        join(dir, typed, path);
        if (is_dir(path)) {                             /* a folder typed: go there */
            snprintf(dir, sizeof dir, "%s", path);
            typed[0] = 0;
            f.at = 0;
            reread = 1;
            continue;
        }
        if (save && kinds && *kinds && !strchr(base_name(path), '.')) {
            size_t n = strlen(path);
            snprintf(path + n, sizeof path - n, ".%.*s", (int)strcspn(kinds, ";"), kinds);
        }
        if (!save) {
            FILE *t = fopen(path, "rb");
            if (!t) {
                tkg_message(title, "There is no file of that name here.");
                continue;
            }
            fclose(t);
        }
        snprintf(out, TK_PATH, "%s", path);
        return 0;
    }
}
