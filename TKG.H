/* TKG.H - TK for graphics screens: the same menu bar, key row, dialogs,
 * mouse and themes as TK, drawn in pixels, for programs that work on
 * pictures (a paint program, a map editor, a game's tools).
 *
 * Part of TK, the DOSDev Toolkit. Free for any use: see LICENSE.
 *
 * A TKG program has a frame buffer, tkg_pixels: one number, 0x00RRGGBB,
 * for each pixel of the screen, row by row. Everything is drawn into it
 * (by TKG's calls or by the program, straight into the array), and
 * tkg_show puts it on the screen with the mouse pointer on top. The
 * screen is 640 x 480 in true colour when the display has it (VESA),
 * and 320 x 200 in 256 colours when not; a program asks tkg_w and tkg_h
 * and lays itself out to suit.
 *
 * The keys, the menu tables and the key row are TK's own (TK.H): a
 * program that has been written for one reads the same for the other.
 * What differs is that places are pixels (x across, y down), not rows
 * and columns, and that colours are asked for by role (tkg_colour).
 *
 * A program's life:
 *     static const TKG_App app = { menus, keys, draw, command, key };
 *     if (tkg_init(&app, 0) != 0) { puts(tkg_error()); return 1; }
 *     tkg_run();
 *     tkg_done();
 *     return tkg_exit_code();
 * It compiles TKG.C and TKGDOS.C in with its own files (TKGHOST.C in
 * place of TKGDOS.C for tests on Linux). It needs none of TK's .C files.
 * README.md beside this file is the guide, with the example walked
 * through.
 */
#ifndef TKG_H
#define TKG_H

#include "TK.H"     /* the keys (TK_F1, TK_ALT ...), TK_Item, TK_Menu, TK_KeyItem */

#define TKG_VERSION "0.5.1"

/* ==== the screen =============================================================== */
extern unsigned *tkg_pixels;           /* tkg_w * tkg_h pixels, 0x00RRGGBB; (x, y) is [y * tkg_w + x] */
extern int tkg_w, tkg_h;               /* 640 x 480, or 320 x 200 */
extern int tkg_cw, tkg_ch;             /* a character: 8 wide, and 16 high (640 x 480) or 8 (320 x 200) */
extern int tkg_bar;                    /* the height of the menu bar, and of the key row */

/* ==== colours ================================================================== */
/* A colour is asked for by what it is for. The sixteen colours behind
 * the roles are DOSDev's theme when the program was started from DOSDev
 * (DOSDEV_PALETTE), and Borland's blue otherwise. */
enum {
    TKG_DESK,          /* the background of the program's own area */
    TKG_DESK_TEXT,     /* text on it */
    TKG_BAR,           /* the menu bar and the key row */
    TKG_BAR_TEXT,
    TKG_HOT,           /* a hot letter, and a key's name in the key row */
    TKG_SEL,           /* the lit item of a menu or a list */
    TKG_SEL_TEXT,
    TKG_BOX,           /* a dialog or a panel */
    TKG_BOX_TEXT,
    TKG_FRAME,         /* a box's frame, a button's edge */
    TKG_FIELD,         /* a line to type in, the inside of a list */
    TKG_FIELD_TEXT,
    TKG_FOCUS,         /* the edge of the part the keys go to */
    TKG_DIM,           /* text that is there but can't be used */
    TKG_ROLES
};
unsigned tkg_colour(int role);
unsigned tkg_theme(int n);             /* colour n (0 to 15) of the theme, as it is */
/* A colour between a and b: weight 0 is a, 8 is b. */
unsigned tkg_blend(unsigned a, unsigned b, int weight);

/* ==== drawing ================================================================== */
/* All of these draw into tkg_pixels and are cut at the screen's edges:
 * nothing is ever written outside the array. */
void tkg_pixel(int x, int y, unsigned colour);
void tkg_fill(int x, int y, int w, int h, unsigned colour);     /* a filled rectangle */
void tkg_frame(int x, int y, int w, int h, unsigned colour);    /* its edge, one pixel thick */
void tkg_shadow(int x, int y, int w, int h);                    /* darkens what is right of and below a box */
/* Text, its top left at x, y. Characters are the DOS screen's own (code
 * page 437). Returns the x after the last character. */
int  tkg_text(int x, int y, const char *s, unsigned colour);
/* The same, at most w pixels wide: a text too long is cut, ending "..". */
int  tkg_text_fit(int x, int y, const char *s, unsigned colour, int w);
/* Text with a hot letter: "~O~pen" draws Open with the O in colour hot. */
int  tkg_hot(int x, int y, const char *s, unsigned colour, unsigned hot);
int  tkg_text_w(const char *s);        /* how wide tkg_text would draw it (a "~O~" counts as one letter) */
/* A box with a frame, a shadow and a title on its top edge: what a
 * dialog is drawn in. A panel is the same without the shadow, for the
 * parts of a program's own screen. */
void tkg_box(int x, int y, int w, int h, const char *title);
void tkg_panel(int x, int y, int w, int h, const char *title, int focus);
/* A button: its label ("~O~K") in the middle of w pixels, tkg_bar high.
 * focus 1 draws it lit. */
void tkg_button(int x, int y, int w, const char *label, int focus);

/* Put the frame buffer on the screen, with the mouse pointer over it.
 * tkg_run does this itself; a program calls it in a loop of its own. */
void tkg_show(void);

/* ==== the mouse ================================================================ */
/* When a key is TK_MOUSE, tkg_mouse says what happened (TK_PRESS,
 * TK_RELEASE, TK_DRAG, TK_WHEEL, TK_DOUBLE, as in TK.H) and where, in
 * pixels. button is 1 for the left button and 2 for the right; while
 * dragging it is the button held. tkg_mouse.x and y are kept up to date
 * between events too, so a program can ask where the pointer is. */
typedef struct { int x, y, event, button, wheel; } TKG_Mouse;
extern TKG_Mouse tkg_mouse;
/* 1 if the mouse is inside this rectangle. */
int  tkg_in(int x, int y, int w, int h);

/* ==== the program, and its main loop =========================================== */
/* What a program gives TKG. The tables are TK's (see TK.H). draw draws
 * the program's own area (tkg_client says where it is; TKG has filled
 * it with TKG_DESK, and draws the bar and the key row itself). command
 * gets a menu item's command; key gets every other key and returns 1 if
 * it used it. idle, if given, is called again and again while no key
 * comes (to move an animation on); a program that changes its picture
 * there calls tkg_paint. Any of them may be NULL.
 * A menu item's key that is a plain letter is written as a capital
 * ('G') and answers the small letter too. */
typedef struct {
    const TK_Menu *menus;
    const TK_KeyItem *keys;
    void (*draw)(void);
    void (*command)(int cmd);
    int  (*key)(int k);
    void (*idle)(void);
} TKG_App;

/* Take the screen. small 0 asks for 640 x 480 and takes 320 x 200 if
 * the display has no true colour; small 1 asks for 320 x 200. Returns
 * 0, or -1 when no graphics screen could be had (tkg_error says why, in
 * words for the DOS prompt; the screen is as it was). */
int  tkg_init(const TKG_App *app, int small);
const char *tkg_error(void);
void tkg_done(void);                   /* back to text mode; safe to call twice */
/* Change between the two sizes while running. Returns 0, or -1 if the
 * other size can't be had (the screen is then as it was). */
int  tkg_set_size(int small);
/* The part of the screen that is the program's own: under the menu
 * bar, above the key row. */
void tkg_client(int *x, int *y, int *w, int *h);

int  tkg_run(void);                    /* the loop: draw, wait for a key, act; until tkg_quit */
void tkg_quit(void);
/* Draw everything into the frame buffer (the desk, the program's draw,
 * the bar, the key row) and show it. */
void tkg_paint(void);
/* Wait for the next key or mouse event and return it. tkg_poll returns
 * TK_NONE at once when there is none. */
int  tkg_key(void);
int  tkg_poll(void);
void tkg_keys_drop(void);              /* let go of every key and mouse event waiting */
/* What the right end of the key row says ("16 x 16  ink 5"), until
 * changed. NULL or "" for nothing. */
void tkg_status(const char *text);
unsigned long tkg_ms(void);            /* milliseconds since tkg_init */

/* Leaving, as in TK: started from DOSDev's menu (DOSDEV_BACK is "1") a
 * program ends with code 100 to go back to it, and 0 to stay at the DOS
 * prompt. TKG_EXIT_ITEMS(cmd) at the end of the File menu gives the
 * right items for both cases; tkg_exit_code is what main returns. */
int  tkg_host_back(void);
int  tkg_exit_back_shown(int cmd);
int  tkg_exit_plain_shown(int cmd);
#define TKG_EXIT_ITEMS(cmd) \
    { "E~x~it to DOSDev", "Alt+X", TK_ALT | 'X', (cmd), NULL, tkg_exit_back_shown }, \
    { "Exit to DO~S~", "", 0, (cmd) | TK_EXIT_DOS, NULL, tkg_exit_back_shown }, \
    { "E~x~it", "Alt+X", TK_ALT | 'X', (cmd), NULL, tkg_exit_plain_shown }
int  tkg_exit_code(void);

/* ==== dialogs ================================================================== */
/* Each of these draws over the program's screen, waits for an answer,
 * and puts the screen back. They follow TK's: the same arguments in the
 * same order, the same answers. */
/* For a dialog of the program's own making. Each time round its loop
 * it calls this, which draws the whole screen afresh and a box of
 * w x h pixels in the middle of it, and says where the box is; then it
 * draws what goes in the box, calls tkg_show, and waits with tkg_key:
 *     for (;;) {
 *         tkg_dialog(w, h, "Colour", &x, &y);
 *         ...draw at x, y...
 *         tkg_show();
 *         k = tkg_key();
 *         if (k == TK_ESC) return -1;
 *         ...
 *     }
 */
void tkg_dialog(int w, int h, const char *title, int *x, int *y);
/* A message with an OK button. '\n' starts a line; long lines are
 * wrapped at spaces. Returns 0. */
int  tkg_message(const char *title, const char *text);
/* A question with buttons, given as "~S~ave|~D~iscard|Cancel". Button
 * def is lit first. Returns the button chosen (0 the first), or -1 for
 * Esc. */
int  tkg_ask(const char *title, const char *text, const char *buttons, int def);
/* A line to type, under a label. buf holds what is shown first (the
 * first character typed replaces it) and gets what was typed, at most
 * max - 1 characters. Returns 0 for Enter, -1 for Esc. */
int  tkg_input(const char *title, const char *label, char *buf, int max);
/* A list to choose from, item sel lit first. Returns the item chosen,
 * or -1 for Esc. */
int  tkg_pick(const char *title, const char *const *items, int n, int sel);
/* A file's name. dir is the folder shown first (NULL or "": the
 * current one). kinds says which files are listed: "BMP;PCX", or NULL
 * for all. out (TK_PATH bytes) holds the name offered first, and gets
 * the whole path chosen. With save 1, a name that isn't there yet may
 * be typed, and a name without a kind gets the first of kinds; with
 * save 0 the file must be there. Returns 0, or -1 for Esc. */
int  tkg_pick_file(const char *title, const char *dir, const char *kinds, char *out, int save);

/* ==== for the platforms (TKGDOS.C, TKGHOST.C) ================================== */
/* What TKG.C asks of the machine. A program doesn't call these. */
const char *tkg_plat_open(int small, int *w, int *h);  /* NULL, or why not */
void tkg_plat_close(void);
/* Rows y0 to y1 - 1 of the picture (w * h pixels) onto the screen. */
void tkg_plat_show(const unsigned *pixels, int y0, int y1);
/* The next key (TK's codes), or TK_NONE. The mouse is asked separately:
 * where it is, which buttons are down (bit 0 left, bit 1 right), and
 * the wheel's steps since the last call. Returns 0 without a mouse. */
int  tkg_plat_key(void);
int  tkg_plat_mouse(int *x, int *y, int *buttons, int *wheel);
unsigned long tkg_plat_ms(void);
void tkg_plat_idle(void);              /* nothing to do: let the machine rest */
/* The dots of character c (0 to 255): h bytes (8 or 16), a row each,
 * the leftmost dot the highest bit. */
const unsigned char *tkg_plat_glyph(int c, int h);

#endif
