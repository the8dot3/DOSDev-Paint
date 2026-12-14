/* Part of TK, the DOSDev Toolkit. zlib licence: see LICENSE. */
/* TK - the DOSDev Toolkit 0.5.1: a small library for text-mode DOS programs
 * with a menu bar, windows, dialogs, a status row, a key row and a mouse,
 * in the style of DE (the editor) and DS (the file navigator).
 *
 * A program includes this file and compiles TK's .C files in with its
 * own. Only TKDOS.C knows it runs on DOS; on Linux, host/TKHOST.C stands
 * in for it, so a program built on TK is tested there with scripted keys.
 *
 * Every call says what it does, what it returns and how it fails. Nothing
 * in TK ends the program, except running out of memory, which puts the
 * screen back first.
 *
 * TOUR.md explains how it all works, and why. */
#ifndef TK_H
#define TK_H

#include <stdio.h>
#include <stddef.h>

#define TK_VERSION "0.5.1"
#define TK_PATH    260                 /* the longest path, with its 0, TK keeps */

/* ==== keys ===================================================================== */
/* A key is an int: a character (32-255), one of the codes below, or either
 * with TK_SHIFT, TK_CTRL or TK_ALT added. Ctrl+C is TK_CTRL | 'C', Alt+X is
 * TK_ALT | 'X' (a capital letter), Shift+Tab is TK_SHIFT | TK_TAB. */
#define TK_BACKSPACE 8
#define TK_TAB       9
#define TK_ENTER     13
#define TK_ESC       27
enum {
    TK_UP = 0x100, TK_DOWN, TK_LEFT, TK_RIGHT, TK_HOME, TK_END, TK_PGUP, TK_PGDN,
    TK_INS, TK_DEL, TK_F1, TK_F2, TK_F3, TK_F4, TK_F5, TK_F6, TK_F7, TK_F8, TK_F9,
    TK_F10, TK_F11, TK_F12,
    TK_MOUSE,                          /* a mouse event: see tk_mouse */
    TK_NONE                            /* no key (never returned by tk_key) */
};
#define TK_SHIFT 0x1000
#define TK_CTRL  0x2000
#define TK_ALT   0x4000
#define TK_MODS  (TK_SHIFT | TK_CTRL | TK_ALT)
#define TK_KBASE(k) ((k) & 0x0FFF)     /* the key without Shift, Ctrl and Alt */

/* ==== the mouse ================================================================ */
/* When a key is TK_MOUSE, tk_mouse says what happened, and where (a screen
 * row and column). TK_DOUBLE is a second press on the same cell within
 * TK_DOUBLE_MS of the first; a third press is a single one again.
 * TK_WHEEL is one step of the wheel: wheel is -1 (up) or +1 (down).
 *
 * The rule TK keeps, and a program should keep too: a menu or a dialog
 * acts on TK_PRESS only, never on TK_DOUBLE. The first press of a double
 * one has already answered a box; the second was not meant for the next
 * box, which may ask something else. */
enum { TK_PRESS = 1, TK_RELEASE, TK_DRAG, TK_WHEEL, TK_DOUBLE };
typedef struct { int row, col, event, wheel; } TK_Mouse;
extern TK_Mouse tk_mouse;
#define TK_DOUBLE_MS 400
/* Every press so far, single or double, counted. A part of a program that
 * keeps the count at its own last press can tell whether the press before
 * this one was its own too (TK_List does). */
extern int tk_mouse_presses;
/* For the platforms: a press of the button at row, col. Returns TK_DOUBLE
 * if it is the second on that cell within TK_DOUBLE_MS, else TK_PRESS. */
int tk_mouse_press(int row, int col);

/* ==== colours: roles and themes (TKSCREEN.C) ==================================== */
/* A colour is an attribute: foreground + 16 * background, as in the PC's
 * video memory. A program draws with roles, never with numbers:
 * tk_attr[TK_A_MENU] is the menu's colour in the theme in use. The roles
 * are DE's and DS's, in their order, each name with TK_ in front. */
enum {
    TK_A_TEXT, TK_A_KEYWORD, TK_A_TYPE, TK_A_COMMENT, TK_A_STRING, TK_A_NUMBER, TK_A_PREPROC,
    TK_A_SYMBOL, TK_A_SELECT, TK_A_MATCH, TK_A_GUTTER, TK_A_GUTTERCUR, TK_A_FRAME, TK_A_TITLE,
    TK_A_SCROLL, TK_A_MENU, TK_A_MENUHOT, TK_A_MENUSEL, TK_A_MENUSELHOT, TK_A_STATUS,
    TK_A_STATUSKEY, TK_A_DIALOG, TK_A_DIALOGFRAME, TK_A_DIALOGHOT, TK_A_INPUT, TK_A_BUTTON,
    TK_A_BUTTONSEL, TK_A_LIST, TK_A_LISTSEL, TK_A_HELP, TK_A_HELPHEAD, TK_A_ERROR, TK_A_GHOST,
    TK_A_MARKERR, TK_A_MARKWARN,
    /* New in 0.2, after the roles above so they keep DE's and DS's numbers:
     * three colours for marking data in a window (a program's fields, its
     * kinds of value), on the window's background, each at least 3:1 on
     * it and plainly unlike text and the others, in every theme. */
    TK_A_MARK1, TK_A_MARK2, TK_A_MARK3,
    TK_A_COUNT
};
extern unsigned char tk_attr[TK_A_COUNT];
/* The themes: 0 follows DOSDev (DOSDEV_PALETTE, if DOSDev set it, else
 * Borland blue), then Borland blue, Midnight, Paper and Solar. */
#define TK_NTHEMES 5
extern int tk_theme;                              /* the one in use */
extern const char *const tk_theme_name[TK_NTHEMES];   /* "Follow DOSDev", "Borland blue" ... */
extern const char *const tk_theme_id[TK_NTHEMES];     /* "follow", "borland" ... for a settings file */
/* Use theme t (0 for any number out of range): fills tk_attr, and gives
 * the screen's 16 colours the theme's values, or puts back the colours
 * TK found. tk_init uses theme 0. */
void tk_theme_set(int t);
/* 1 when the program runs inside DOSDev: DOSDev sets DOSDEV_THEME or
 * DOSDEV_PALETTE. */
int  tk_in_dosdev(void);

/* ==== the screen: cells, and drawing into them (TKSCREEN.C) ====================== */
/* The screen is drawn into an array of cells, tk_cells, tk_rows by
 * tk_cols: a cell is a character | attribute << 8. Nothing reaches the
 * real screen until tk_show. Every drawing call clips at the screen's
 * edges, so drawing partly off the screen is safe. */
extern int tk_rows, tk_cols;
extern unsigned short *tk_cells;
/* The layout: row 0 is the menu bar, the last row the key row, the one
 * above it the status row; the desktop is between. */
#define TK_ROW_BAR    0
#define TK_ROW_STATUS (tk_rows - 2)
#define TK_ROW_KEYS   (tk_rows - 1)
#define TK_DESK_TOP   1
#define TK_DESK_ROWS  (tk_rows - 3)

void tk_put(int r, int c, int ch, int a);           /* one cell, as it is: no tk_safe */
/* A string at r, c in colour a, at most w characters (w < 0: no limit),
 * each through tk_safe. Returns the characters drawn. */
int  tk_text(int r, int c, const char *s, int a, int w);
/* A label with a hot letter: "~O~pen" draws "Open", O in colour ha, the
 * rest in a. Returns the characters drawn (the ~ are not). */
int  tk_hot(int r, int c, const char *s, int a, int ha);
int  tk_hotlen(const char *s);                      /* "~O~pen" is 4 */
int  tk_hotkey(const char *s);                      /* "~O~pen" is 'O' (capital); 0 if none */
void tk_fill(int r, int c, int h, int w, int ch, int a);   /* a rectangle of one cell */
void tk_box(int r, int c, int h, int w, int a, int dbl);   /* filled, with a frame: single or double lines */
void tk_border(int r, int c, int h, int w, int a, int dbl);/* the frame only */
void tk_shadow(int r, int c, int h, int w);         /* dims the cells right of and below a box */
/* A window on the desktop: a frame in TK_A_FRAME (double lines when it has
 * the focus), its title in the top edge in TK_A_TITLE, the inside in
 * TK_A_TEXT. The inside is r + 1 to r + h - 2, c + 1 to c + w - 2. */
void tk_window(int r, int c, int h, int w, const char *title, int focus);
/* A text in the same window's bottom edge, centred, in TK_A_TITLE, as the
 * title is in the top edge: draw it after tk_window. A text longer than
 * w - 6 is cut. */
void tk_window_foot(int r, int c, int h, int w, const char *text);
/* Show the cells on the screen, and the cursor at row, col: cursor 0
 * hidden, 1 a line, 2 a block. Only what changed is written. The mouse
 * pointer is shown too: TK draws it, in every screen size, as the cell
 * under the mouse with its colours swapped; it is never in tk_cells. */
void tk_show(int row, int col, int cursor);

/* Box-drawing characters (code page 437). */
#define TK_CH_H   0xC4
#define TK_CH_V   0xB3
#define TK_CH_TL  0xDA
#define TK_CH_TR  0xBF
#define TK_CH_BL  0xC0
#define TK_CH_BR  0xD9
#define TK_CH_HH  0xCD
#define TK_CH_VV  0xBA
#define TK_CH_TLL 0xC9
#define TK_CH_TRR 0xBB
#define TK_CH_BLL 0xC8
#define TK_CH_BRR 0xBC
#define TK_CH_LT  0xC3
#define TK_CH_RT  0xB4
#define TK_CH_TICK 0xFB                /* the mark of a ticked menu item */

/* ==== character shapes (TKSCREEN.C) ============================================= */
/* On a VGA, a program can give up to 32 characters shapes of its own, for
 * small pictures such as icons. dots16 holds 16 bytes for each character
 * (screens of up to 30 rows: the 8 by 16 font), dots8 8 bytes for each
 * (more rows: 43, 50, 60, the 8 by 8 font): one byte a row, the
 * leftmost dot in the top bit, character i's rows from dots16[16 * i].
 * Either may be NULL: at that height the display's own shapes stay.
 * TK keeps a copy, and gives the shapes again whenever the screen is set
 * up again (a new size, tk_exec, tk_screen_take), where the display can
 * take them. Returns 0, or -1 if they are not shown now: the display
 * can't at this size (no VGA, a VESA text mode, another font) or the
 * screen's height has NULL; they are kept all the same, and shown at a
 * size that allows them. With n out of range, or both NULL, nothing is
 * kept: -1, and the shapes are off.
 * While they are on, tk_text and every TK dialog draw those characters
 * as '.', so a name that holds one never looks like a picture; only
 * tk_put draws them as they are. */
int  tk_shapes(const unsigned char *codes, int n, const unsigned char *dots16, const unsigned char *dots8);
void tk_shapes_off(void);                          /* the display's own shapes back */
int  tk_shapes_on(void);                           /* 1 while the program's shapes are shown */
int  tk_safe(int ch);                              /* ch, or '.' if it is one of those codes */
/* The cells made again, blank, at the platform's size, and the shapes
 * given again: after anything that may have changed the screen. tk_init,
 * tk_lines and tk_exec call it. Fails only by running out of memory. */
void tk_screen_again(void);

/* ==== the program, and its main loop (TKMAIN.C) ================================= */
/* The menu bar is a table. Each menu has a title ("~F~ile") and a list of
 * items ending with TK_MENU_END; TK_MENU_LINE is a line between items. An item
 * has a label ("~O~pen..."), the key shown at its right ("F3"), that key
 * (TK_F3: pressing it does the same as the item), its command (a number
 * above 0, the program's own), and two optional hooks: ticked (1 draws
 * a tick before the label) and shown (0 leaves the item out). */
typedef struct {
    const char *label;
    const char *keys;
    int key;
    int cmd;
    int (*ticked)(int cmd);
    int (*shown)(int cmd);
} TK_Item;
#define TK_MENU_LINE { NULL, NULL, 0, 0, NULL, NULL }
#define TK_MENU_END  { NULL, NULL, 0, -1, NULL, NULL }
/* A menu: its title, and its items. Or, with build, items made each time
 * the menu opens (a list of drives, "On" or "Off" at an item's right):
 * build fills out with at most max items and returns how many. Labels and
 * key texts it gives must stay valid until it is called again: keep them
 * in static buffers. An item's key (F8, Ctrl+R) is looked up only in the
 * menus' items tables, never by calling build, so a key costs no menu
 * made: a built menu whose items have keys gives those items in items
 * too, which is then used for the keys only (items may be NULL when none
 * has a key). A list of menus ends with { NULL }. */
typedef struct {
    const char *title;
    const TK_Item *items;
    int (*build)(TK_Item *out, int max);
} TK_Menu;
#define TK_MENU_MAX 40                 /* the most items a menu shows */

/* The key row is a table too: each item's text ("F1 Help": the key, a
 * space, what it does), its key, and an optional hook, shown (0 leaves it
 * out). The list ends with { NULL }. Items that don't fit are left out. */
typedef struct { const char *text; int key; int (*shown)(void); } TK_KeyItem;

/* What a program gives TK. draw draws the program's screen into the cells
 * (TK has drawn the bar, cleared the desktop and the status row, and draws
 * the key row after it). command is called with a menu item's command;
 * key with every other key, and returns 1 if it used it. Any of them may
 * be NULL. */
typedef struct {
    const TK_Menu *menus;
    const TK_KeyItem *keys;
    void (*draw)(void);
    void (*command)(int cmd);
    int  (*key)(int k);
    int first_menu;                    /* the menu F10 lights first: 0, or 1 past a system menu */
} TK_App;
extern const TK_App *tk_app;           /* the one tk_init was given */

/* Take the screen: the platform set up, TK's crash handlers on, theme 0.
 * Ctrl+C becomes a key (TK_CTRL | 'C'), not a way to stop. Ctrl+Break
 * does nothing at all: DJGPP turns it into SIGINT, which TK ignores, and
 * the BIOS's key for it (0000h) is passed over (tested on a pretend DOS
 * only). tk_done is also registered with atexit, once, so a program that
 * calls exit() or returns from main without tk_done still gives the
 * screen back. The screen keeps the size it has, and the platform keeps
 * DOS's own, to put it back after another program and at the end.
 * Returns 0 (also if TK has the
 * screen already: then nothing more is done), or -1 if the screen is
 * smaller than 80 x 25 (nothing has changed then: the program should say
 * so and end). */
int  tk_init(const TK_App *app);
/* PROGRAM /CHECK FILE: a build's check that the program it made starts.
 * When argv[1] is /CHECK (or -check, in any capitals), TK takes the
 * screen and gives it back (tk_init, tk_done) without waiting for a key,
 * writes "NAME ok" and a line end into FILE, and returns the exit status:
 * 0, or 1 (a small screen, no FILE, a FILE that can't be written; it
 * says why on stderr). Otherwise it returns -1 and does nothing. First
 * thing in main:
 *     int st = tk_check(argc, argv, "HELLO 0.4");
 *     if (st >= 0)
 *         return st;                                                      */
int  tk_check(int argc, char **argv, const char *name_and_version);
/* Give the screen back: the character shapes, the colours, the lines,
 * the mouse and the cursor as TK found them; on the screen, what DOS
 * showed when tk_init took it, or, after tk_exec, what the last program
 * left there (as much of it as fits, if it left another size; a clean
 * screen after a graphics mode); the crash handlers and Ctrl+C as they
 * were. The program's character shapes are forgotten. Safe to call
 * twice, and before tk_init. */
void tk_done(void);
/* The main loop: until tk_quit, draw (unless keys are waiting), then wait
 * for a key and act on it (tk_handle). Returns 0. It is exactly:
 *     tk_paint(); tk_show(0, 0, 0);
 *     while (tk_running()) {
 *         tk_handle(tk_key());
 *         if (tk_running() && !tk_pending()) { tk_paint(); tk_show(0, 0, 0); }
 *     } */
int  tk_run(void);
void tk_quit(void);                    /* tk_running says 0 from now: tk_run ends after this key */
/* Two ways out, as DOSDev wants them. DOSDev sets DOSDEV_BACK=1 when it
 * starts a program straight from its menu, and after the program runs
 * IF ERRORLEVEL 100 IF NOT ERRORLEVEL 101 EXIT: exit code 100, exactly,
 * closes the DOS session and DOSDev's menu is back; 0 leaves you at the
 * DOS prompt. tk_host_back says whether the program was started so (1:
 * DOSDEV_BACK is exactly "1"), or not (0).
 * A program puts TK_EXIT_ITEMS(CMD_EXIT) at the end of its File menu,
 * does what leaving needs on CMD_EXIT and calls tk_quit, and ends main
 * with  tk_done(); return tk_exit_code();  Started from DOSDev's menu,
 * the menu shows "Exit to DOSDev" (Alt+X: code 100) and "Exit to DOS"
 * (code 0); else the one "Exit" (Alt+X: code 0), as before. Both items
 * give the program the same command: TK notes which was chosen (the
 * TK_EXIT_DOS bit, which TK takes off before the program sees it). If the
 * program doesn't leave (it asked "Save changes?" and was told Cancel),
 * the choice is forgotten. A tk_quit from anywhere else ends as Alt+X
 * would. After an Exit to DOS chosen there, tk_exit_code also writes one
 * line at the DOS prompt, once: "This is a DOS prompt: type EXIT to go
 * back to DOSDev." (call it after tk_done, as above). tk_check's /CHECK
 * always ends with 0. A program run by tk_exec
 * gets DOSDEV_BACK empty: it was not started by DOSDev's menu. */
#define TK_EXIT_DOS 0x40000000
int  tk_host_back(void);
int  tk_exit_back_shown(int cmd);      /* the hooks TK_EXIT_ITEMS uses */
int  tk_exit_plain_shown(int cmd);
#define TK_EXIT_ITEMS(cmd) \
    { "E~x~it to DOSDev", "Alt+X", TK_ALT | 'X', (cmd), NULL, tk_exit_back_shown }, \
    { "Exit to DO~S~", "", 0, (cmd) | TK_EXIT_DOS, NULL, tk_exit_back_shown }, \
    { "E~x~it", "Alt+X", TK_ALT | 'X', (cmd), NULL, tk_exit_plain_shown }
int  tk_exit_code(void);               /* 100 or 0, as above: what main returns */
int  tk_running(void);                 /* 1 from tk_init (and tk_run) until tk_quit */
/* Draw everything into the cells: the bar, the desktop, the program
 * (draw), the status row and the key row. Every dialog calls it, so the
 * program shows beneath. */
void tk_paint(void);
/* The next key or mouse event, waiting for one. A single press on an item
 * of the key row is returned as that item's key. */
int  tk_key(void);
int  tk_pending(void);                 /* 1 if a key (or a wheel step) is waiting already */
/* The key that is waiting, left waiting (the next tk_key returns it), or
 * TK_NONE if none is. A long job can look for Esc this way without taking
 * the other keys typed meanwhile:
 *     if (tk_peek() == TK_ESC) { tk_key(); ...stop... }
 * Mouse events are not seen by it. */
int  tk_peek(void);
/* What tk_run does with one key, in this order:
 *   1. the menus: F10, Alt and a title's letter, a press on the bar;
 *   2. an item's key that is an F key, or has Ctrl or Alt (an
 *      "accelerator"): that item's command;
 *   3. the program's key function;
 *   4. an item's other key (Enter, Del, a character): its command.
 * Only shown items count. So the program's key function can't switch off
 * F1 or Alt+X, however many keys it takes; and it sees Enter or Del
 * before an item with that key does, so a list can have Enter while File
 * > Open shows it too. To take an F key for itself in some state, a
 * program hides that item then (its shown hook). Returns 1 if something
 * used the key. */
int  tk_handle(int k);
/* The status row: left from column 1, right ending one column from the
 * edge. The left one is cut so it never covers the right one. */
void tk_status(const char *left, const char *right);
/* The status row from parts: parts[0] to parts[n - 1] from column 1, two
 * spaces apart, most important first, and right as tk_status puts it.
 * When they do not all fit, the last parts are dropped, whole, until the
 * rest do; a first part longer than the room is cut. An empty or NULL
 * part is passed over; right may be NULL (none). */
void tk_status_parts(const char *const *parts, int n, const char *right);
/* ==== screen sizes (TKMAIN.C) ===================================================== */
/* A text screen's size, in characters, and how the display makes it
 * ("VGA, the 8 by 16 font", "VESA text mode 10Ch", "as DOS had it"). */
typedef struct { int rows, cols; char how[40]; } TK_Size;
#define TK_MAX_SIZES 12
/* The sizes this display can show, at most max of them, into out; returns
 * how many. On a VGA: 80 x 25, 80 x 43 and 80 x 50; with a VESA BIOS, the
 * text modes 108h to 10Ch it lists and can show (80 x 60, 132 x 25, 43,
 * 50, 60); DOS's own size is always among them. */
int  tk_sizes(TK_Size *out, int max);
/* Change the screen to cols x rows, one of tk_sizes (0 x 0: DOS's own
 * size, whatever it is). Returns 0 if the
 * screen is that size now, or -1: not one of tk_sizes, or the display
 * would not (then it is DOS's own size again). Either way the cells are
 * made again at the size the screen has, the shapes given again, and
 * the program should draw everything. The size lasts while TK has the
 * screen: DOS gets its own back around tk_exec (and the program's comes
 * back after) and on every way out. */
int  tk_set_size(int cols, int rows);
/* A ready-made dialog: the sizes in a list, the one now marked; Enter
 * changes to the one lit. Its first entry is the program's default size,
 * by the rule below: "DOSDev's setting (132 x 50)", "DOSDev's setting
 * (DOS's own size)", or, outside DOSDev, "No size of its own (DOS's)".
 * Returns 0 if the screen is the size chosen (the program saves it as
 * its own), TK_SIZE_DEFAULT if the first entry was chosen (the screen is
 * then the default size, and the program forgets its own), or -1 for
 * Esc, or if the change failed, the first entry's too (a message then
 * says so, and the screen keeps the size it has). In a menu:
 *     { "Screen ~s~ize...", "", 0, CMD_SIZE }   and   tk_pick_size();   */
#define TK_SIZE_DEFAULT 1
int  tk_pick_size(void);
/* DOSDev's default size: DOSDev sets DOSDEV_SCREEN=COLSxROWS (such as
 * 132x50; x or X) in its DOS sessions when the user chose one. Returns 0 and the
 * size if it is there, written so, and one of tk_sizes; else -1, and
 * *cols and *rows as they were. The rule every program follows at its
 * start: its own saved size wins; else DOSDev's; else DOS's own:
 *     if (saved_cols)
 *         tk_set_size(saved_cols, saved_rows);
 *     else if (!tk_size_default(&cols, &rows))
 *         tk_set_size(cols, rows);                                        */
int  tk_size_default(int *cols, int *rows);
/* 25 or 50 lines (or 43, 60), keeping the columns: tk_set_size(tk_cols,
 * lines). At 80 columns it is 0.1's tk_lines; at 132 it gives 132 x 50.
 * Returns how many lines the screen has now. */
int  tk_lines(int lines);

/* ==== the display for the program itself (TKMAIN.C) =============================== */
/* For a program that shows something TK can't, such as a picture in a
 * graphics mode. tk_screen_give leaves the display as tk_exec leaves it
 * for another program: the VGA's own shapes, DOS's own text mode, size,
 * font, colours and cursor, and DOS's text. The program may then set any
 * video mode it likes. Until tk_screen_take, TK shows nothing and draws
 * no pointer (tk_show and the dialogs draw only into tk_cells), but
 * tk_key, tk_peek and tk_pending still work: keys come as usual, and a
 * mouse event's row and col are in the cells of the size TK had. TK's
 * critical-error handler, crash handlers and Ctrl+C stay; if the program
 * crashes or ends meanwhile, DOS's text mode is set again, whatever mode
 * the program left. tk_screen_take takes the display back from whatever
 * mode it is in: DOS's mode, then the program's size, colours, shapes
 * and mouse again, and everything drawn (tk_paint, tk_show).
 *     tk_screen_give();
 *     set_mode_13h();                   (the program's own code)
 *     draw_picture();
 *     tk_key();                         (until a key)
 *     tk_screen_take();
 *     (nothing more: the program's screen is back)                       */
void tk_screen_give(void);
void tk_screen_take(void);

/* ==== the menu bar (TKMENU.C) ===================================================== */
/* tk_paint and tk_handle use these two; a program with a loop of its own
 * uses them through those. */
void tk_menu_bar(void);                /* draws row 0: the titles of tk_app's menus */
/* F10 (the bar, its first title lit), Alt and a title's hot letter (that
 * menu, open), or a press on a title: runs the menus until an item is
 * chosen, and returns its command, or 0 if none was. For any other key it
 * does nothing and returns -1. Left and Right go along the bar; Up, Down,
 * Home and End along a menu (past its lines); Enter or an item's letter
 * chooses; a press and release on an item chooses it; Esc, F10, or a
 * press outside closes. A menu shows at most TK_DESK_ROWS - 2 items (20
 * at 25 lines, 45 at 50), so its box ends above the status row; items
 * past that are not shown and can't be chosen in the menu, but their
 * keys still work. */
int  tk_menu_key(int k);

/* ==== running another program (TKMAIN.C) ======================================== */
/* The status row as text (such as "Copying D:\SRC\MAIN.C"), shown at
 * once, with "Esc stops" at its right, while a long job goes on. Keys
 * typed meanwhile are let go, but for Esc: then ask (a question, with
 * "~S~top" lit and "~G~o on"; NULL: no question). Returns 1 to stop, 0 to
 * go on. Call it between steps of the job: nothing is drawn but the
 * status row (and the program, after a question). */
int  tk_progress(const char *text, const char *ask);

/* Run a DOS command, giving it the screen as DOS had it (DOS's colours,
 * shapes, lines, cursor and critical-error handler), then take the screen
 * back. With TK_EXEC_PAUSE, the program's output stays, under "Press a
 * key to go back.", until a key; with TK_EXEC_SHELL, "Type EXIT to come
 * back." is written first, for a DOS prompt. Returns the program's exit
 * status, or -1 if it couldn't be run (also when cmd is longer than
 * TK_CMD_MAX, as DOS takes no more). The screen may come back another
 * size: the cells are made again. DOSDEV_BACK is empty while the program
 * runs, and as it was after (TK.H, two ways out). */
enum { TK_EXEC_PAUSE = 1, TK_EXEC_SHELL = 2 };
#define TK_CMD_MAX 126
int  tk_exec(const char *cmd, int flags);

/* ==== dialogs (TKDIALOG.C) ======================================================= */
/* Each dialog runs its own small loop until it has an answer, drawing the
 * program beneath it (tk_paint). They take keys and single presses of the
 * mouse; a double press does nothing in them, but for one place: in the
 * file picker's list, a double press on an entry whose first press was
 * the list's own opens it, as Enter does (TK_List). Like every drawing
 * call, they are for use between tk_init and tk_done. */

/* A message in a box with an OK button. Returns 0 for Enter (or OK), -1
 * for Esc. The text is wrapped at spaces into lines of at most 52
 * characters on 80 columns, tk_cols - 28 on a wider screen, 70 at most
 * ('\n' starts a line); at most tk_rows - 9 lines are shown (16 on 25
 * rows, 51 on 60), and if there is more, the last ends with "...". So a
 * program says the facts that matter first, and a long path once, last.
 * The box is made wide enough
 * for the title, up to the screen's width less 4; a title longer than
 * that is cut, ending with "...". */
int  tk_message(const char *title, const char *text);
/* A question with buttons, given as "~R~un|~E~dit|Cancel" (at most 8; ~X~
 * marks a hot key). Button def is lit first, so Enter alone takes it.
 * Returns the number of the button chosen (0 the first), or -1 for Esc.
 * The text and the title have tk_message's limits. */
int  tk_ask(const char *title, const char *text, const char *buttons, int def);
/* Every key and mouse event waiting is let go. A program calls it just
 * before a question that comes in the middle of a job (a file already
 * there), so a key typed before the question was on the screen can't
 * answer it. */
void tk_keys_drop(void);
/* A line to type, under a label. buf holds what is shown first (the first
 * character typed replaces all of it) and gets what was typed, at most
 * max - 1 characters. Returns 0 for Enter (or OK), -1 for Esc (buf then
 * holds what was typed so far), or -1 at once if max is below 1. */
int  tk_input(const char *title, const char *label, char *buf, int max);
/* A short list in a box with its top left at r, c (moved to fit; r or c
 * below 0: centred), item sel lit first. Returns the item chosen with
 * Enter, a press, or its first letter, or -1 for Esc, a press outside, or
 * n below 1. */
int  tk_pick(const char *title, const char *const *items, int n, int sel, int r, int c);
/* A manual: lines is an array of lines ending with NULL. Its first line
 * is its title; a line underlined with a line of dashes starts a topic.
 * Shows the contents (the first paragraph, then the topics), or the topic
 * called topic when topic isn't NULL, until Esc. */
void tk_manual(const char *const *lines, const char *topic);

/* (A question's buttons go on one row, or more when the box can't hold
 * them on one: at most 8, each on the box's width.) */

/* The parts the dialogs are made of, for a program's own dialogs (TOUR.md
 * has one with two lines to type). */
/* A dialog's box: a double frame in TK_A_DIALOGFRAME with the title in it,
 * the inside in TK_A_DIALOG, and a shadow. */
void tk_frame(int r, int c, int h, int w, const char *title);
/* A button, " label ": the lit one (focus) in TK_A_BUTTONSEL with a mark
 * at each end, the others in TK_A_LIST. Returns its width. */
int  tk_button(int r, int c, const char *label, int focus);
/* A line to type, inside a dialog. Set buf (holding what is shown first)
 * and max, and the rest to 0 (TK_Field f = { buf, sizeof buf };).
 * tk_field_draw draws it at r, c, w wide, and returns the column of its
 * cursor; tk_field_key takes a key (typing, Backspace, Del, Left, Right,
 * Home, End, a press on the line) and returns 1 if it used it. */
typedef struct { char *buf; int max, pos, off, edited, r, c, w; } TK_Field;
int  tk_field_draw(TK_Field *f, int r, int c, int w);
int  tk_field_key(TK_Field *f, int k);

/* ==== a list in a window (TKDIALOG.C) ============================================ */
/* A list of n items, cur the selected one, top the first shown. Set n
 * and the rest to 0 (TK_List l = { 0 }; l.n = ...). tk_list_draw draws
 * rows r to r + h - 1, columns c to c + w - 1, each item's label from
 * label(i, ctx), the selected one lit (in TK_A_LISTSEL when focus is set,
 * else TK_A_SELECT). tk_list_key takes a key or mouse event: Up, Down,
 * PgUp, PgDn, Home, End, the wheel, a press on a row. Returns 0 if it was
 * not the list's, TK_USED if the list used it, TK_CHOSEN for Enter or a
 * double press on a row whose first press was the list's own. */
typedef struct { int n, cur, top, own_press, r, c, h, w; } TK_List;
/* label may give each row's text in one static buffer of its own: TK
 * draws a label before it asks for the next one. */
enum { TK_USED = 1, TK_CHOSEN = 2 };
void tk_list_draw(TK_List *l, int r, int c, int h, int w, const char *(*label)(int i, void *ctx), void *ctx,
                  int focus);
int  tk_list_key(TK_List *l, int k);

/* ==== files and folders (TKFILES.C) ============================================== */
/* A path is DOS's: "D:\PROJ\MAIN.C", a drive's root "D:\". No other path
 * ends in \. On the host, the stand-in platform maps each drive to a
 * folder. */
enum { TK_FA_DIR = 1, TK_FA_RDONLY = 2, TK_FA_HIDDEN = 4, TK_FA_SYSTEM = 8, TK_FA_LINK = 16 };
typedef struct { char name[TK_PATH]; long size; long mtime; unsigned char attr; } TK_Entry;
/* A folder's entries, sorted: folders first, then by name without regard
 * to case. With TK_DIR_HIDDEN, hidden ones too; with TK_DIR_FILES, files
 * only. Returns 0 (*out an array to free, *n entries), or -1 if the
 * folder can't be read (*out NULL, *n 0). */
enum { TK_DIR_HIDDEN = 1, TK_DIR_FILES = 2 };
int  tk_dir_read(const char *dir, TK_Entry **out, int *n, int flags);
int  tk_stat(const char *path, TK_Entry *e);       /* one entry: 0, or -1 if nothing has that name */
int  tk_drives(char *letters);                     /* "ACD", 27 bytes: the drives there are; returns how many */
void tk_cwd(char *out);                            /* the current folder, TK_PATH bytes */
int  tk_chdir(const char *path);                   /* DOS's current drive and folder: 0, or -1 */
int  tk_is_root(const char *path);                 /* 1 for "D:\" */
void tk_parent(const char *path, char *out);       /* "D:\A\B" to "D:\A"; a root gives itself */
/* "D:\A" and "X.C" to "D:\A\X.C". Returns 0, or -1 if it does not fit in
 * TK_PATH (out then holds the first TK_PATH - 1 characters: not a path to use). */
int  tk_join(const char *dir, const char *name, char *out);
const char *tk_base_name(const char *path);        /* the part after the last \, / or : */
FILE *tk_fopen(const char *path, const char *mode);/* C's fopen, on a TK path: NULL if it fails */
int  tk_remove(const char *path);                  /* a file: 0, or -1 */
int  tk_rename(const char *from, const char *to);  /* 0, or -1 (also if to exists: nothing is replaced) */
int  tk_mkdir(const char *path);                   /* a folder: 0, or -1 (also if it is there) */
int  tk_rmdir(const char *path);                   /* an empty folder: 0, or -1 */
int  tk_set_time(const char *path, long mtime);    /* a file's time (as TK_Entry's): 0, or -1 */
/* A file's or folder's read-only, hidden and system bits (TK_FA_RDONLY,
 * TK_FA_HIDDEN, TK_FA_SYSTEM; the others are kept as they are): 0, or -1. */
int  tk_set_attr(const char *path, int attr);
long long tk_free(const char *path);               /* bytes free on its drive, or -1 if that can't be known */
int  tk_long_names(const char *path);              /* 1 if its drive takes long names, else 0 */
/* The path as the drive itself names it, so two spellings of one folder
 * ("D:\MYPROJ~1", "D:\My projects", one through SUBST) compare equal: 0,
 * or -1 if it has none (out is then path as it is). out: TK_PATH bytes. */
int  tk_true_name(const char *path, char *out);
void tk_drive_dir(int letter, char *out);          /* that drive's current folder, "C:\DOS": TK_PATH bytes */
/* A program on DOS's PATH: 1 and its path in out (TK_PATH bytes) for the
 * first PROGRAM.COM, .EXE or .BAT found, else 0 and out empty. */
int  tk_which(const char *program, char *out);
/* DOSBox-X keeps the list of each folder it has read from a host folder,
 * and doesn't see a file put there from outside (from Linux) until told
 * to read it again. Inside DOSDev (tk_in_dosdev), this has it read the
 * drive of path (a whole path, "D:\\PROJ") again, by its RESCAN command,
 * quietly: call it before reading a folder the user asked to see afresh.
 * Outside DOSDev it does nothing. */
void tk_rescan(const char *path);
/* The file picker: a box listing a folder (dir; NULL or empty: the
 * current one), its folders first, ".." to go up, and at a drive's root
 * ".." for the list of drives. Enter (or a double press) on a folder goes
 * in, on a file chooses it; Esc cancels. flags: 0, or TK_DIR_HIDDEN to
 * show hidden entries too (TK_DIR_FILES is not used: the folders are
 * always shown). Returns 0 with the file's path in out (TK_PATH bytes), or
 * -1. A folder that can't be read, or an entry whose path would be longer
 * than TK_PATH - 1, is said so in a message, and the picker stays where
 * it was. */
int  tk_pick_file(const char *title, const char *dir, char *out, int flags);

/* ==== settings: .ini files (TKINI.C) ============================================== */
/* An .ini file read into memory, every line kept as it was: "key = value"
 * lines, [section] lines, comments (# or ;) and anything else. tk_ini_set
 * changes or adds a line, and tk_ini_save writes the file with every
 * other line as it was. Keys and sections are found in any capitals.
 * Start with TK_Ini ini = { 0 }; end with tk_ini_free. */
typedef struct { char **line; int n; } TK_Ini;
/* Reads path (at most TK_INI_MAX bytes of it). Returns 0, or -1 if it
 * can't be read: ini is then empty, which is no error for a settings
 * file that isn't there yet. */
#define TK_INI_MAX 16384L
int  tk_ini_load(TK_Ini *ini, const char *path);
/* The value of the last line for key in section (NULL: in any section,
 * or before the first), without spaces around it, or NULL if there is
 * none. The value is in a buffer the next tk_ini_get uses again; it is
 * cut at 511 characters. */
const char *tk_ini_get(const TK_Ini *ini, const char *section, const char *key);
/* Every line for key in section (NULL: in any section) gets the value,
 * as "key = value", so the last one, which counts, does. If there is
 * none, a line is added after the section's last line that is not blank
 * (NULL: the lines before the first section), or, for a section the file
 * hasn't, the section and the line at the end of the file. */
void tk_ini_set(TK_Ini *ini, const char *section, const char *key, const char *value);
/* Writes the file, with CR LF line ends: first under a temporary name
 * beside it (TK$INI.TMP), which takes the file's name only once it is
 * whole. Returns 0, or -1 if it can't be written: the file is then as it
 * was; or, if only the last step, the rename, failed, the file is gone
 * and the new settings are in TK$INI.TMP beside it. Also -1, with nothing
 * written, if the temporary file's path would not fit in TK_PATH. */
int  tk_ini_save(const TK_Ini *ini, const char *path);
void tk_ini_free(TK_Ini *ini);

/* ==== small helpers (TKMAIN.C) ===================================================== */
/* Memory that is always there: running out of it puts the screen back,
 * writes "Out of memory." and ends the program with exit status 3. */
void *tk_alloc(void *p, size_t n);                 /* realloc; never NULL */
long  tk_ms(void);                                 /* a clock, in milliseconds (DOS: in 55 ms steps) */
char *tk_strdup(const char *s);
int   tk_eq_nocase(const char *a, const char *b);  /* 1 if equal but for capitals */
void  tk_commas(long v, char *out);                /* 9214 as "9,214"; out holds 32 */

/* ==== the platform: TKDOS.C on DOS, host/TKHOST.C on Linux ============================ */
/* The calls TK makes to the machine. A program does not normally call
 * these: TK's own calls above use them. Each platform keeps the same
 * promises, written here. */
int  tk_plat_init(void);               /* take the screen: 0, or -1 if it is under 80 x 25 */
void tk_plat_done(void);               /* DOS's screen, colours, lines, cursor and handler back */
int  tk_plat_rows(void);
int  tk_plat_cols(void);
void tk_plat_show(const unsigned short *cells, int row, int col, int cursor);
int  tk_plat_key(void);                /* waits for a key or a mouse event (tk_mouse) */
int  tk_plat_pending(void);            /* 1 if a key or a wheel step is waiting */
int  tk_plat_peek(void);               /* that key, not taken, or TK_NONE */
/* One cell straight to the screen, outside tk_plat_show: the mouse
 * pointer as it moves, and the cell it leaves. */
void tk_plat_cell(int row, int col, unsigned short cell);
/* For the platforms: the mouse is now at row, col (each time it moves,
 * with or without an event); TK's pointer follows it. And: the platform
 * has lost track of it (a new screen), so no pointer is drawn until the
 * mouse says where it is. */
void tk_pointer(int row, int col);
void tk_pointer_lost(void);
long tk_plat_ms(void);                 /* a clock in milliseconds (DOS: in 55 ms steps) */
/* The 16 text colours as these R, G, B values (8-bit, colour 0 first);
 * NULL puts back the colours the platform found. */
void tk_plat_palette(const unsigned char rgb[48]);
/* n characters (their codes in codes) get new shapes, height bytes each
 * (16, or 8 above 30 rows). The shapes they had are kept the first time, to
 * be put back. 0, or -1 if the display can't. */
int  tk_plat_shapes(const unsigned char *codes, const unsigned char *dots, int n, int height);
void tk_plat_shapes_done(void);        /* the kept shapes back; nothing if none. Safe twice */
int  tk_plat_sizes(TK_Size *out, int max);   /* as tk_sizes */
/* The screen to cols x rows (0 x 0: DOS's own): 0, or -1 (then at DOS's
 * own size). After it,
 * tk_plat_rows and tk_plat_cols say the size the screen has. */
int  tk_plat_set_size(int cols, int rows);
/* Every entry of a folder but . and .., one call of each for each; each
 * returns 1 to stop early. 0, or -1 if the folder can't be read. On DOS a
 * drive that isn't ready just fails: DOS never asks "Abort, Retry, Fail". */
int  tk_plat_dir(const char *dir, int (*each)(const TK_Entry *e, void *ctx), void *ctx);
int  tk_plat_stat(const char *path, TK_Entry *e);  /* 0, or -1 */
int  tk_plat_drives(char *letters);
void tk_plat_cwd(char *out);
int  tk_plat_chdir(const char *path);
FILE *tk_plat_fopen(const char *path, const char *mode);
int  tk_plat_remove(const char *path);
int  tk_plat_rename(const char *from, const char *to);
/* Runs cmd with the screen as DOS had it, and takes the screen back after
 * (as tk_exec says; TK puts its shapes back itself). The exit status, or
 * -1. */
int  tk_plat_run(const char *cmd, int flags);
void tk_plat_say(const char *line);    /* a line at the DOS prompt, once TK has given the screen back */
void tk_plat_rescan(int letter);       /* DOSBox-X's RESCAN for that drive, quietly */
int  tk_plat_mkdir(const char *path);              /* as tk_mkdir ... */
int  tk_plat_rmdir(const char *path);
int  tk_plat_set_time(const char *path, long mtime);
int  tk_plat_set_attr(const char *path, int attr);
long long tk_plat_free(const char *path);
int  tk_plat_long_names(const char *path);
int  tk_plat_true_name(const char *path, char *out);   /* 0, or -1 (out not set) */
void tk_plat_drive_dir(int letter, char *out);
int  tk_plat_which(const char *program, char *out);
/* The display to the program, as tk_plat_run gives it to another but
 * keeping TK's critical-error handler; and back, from whatever mode. */
void tk_plat_give(void);
void tk_plat_take(void);

/* ==== inside TK: for TK's own files, not for programs ============================== */
void tk_screen_done(void);             /* TKSCREEN.C: the display's shapes and the colours TK found back */
void tk_cells_free(void);              /* TKSCREEN.C: the cells let go, when TK gives up the screen */
extern int tk_given;                   /* TKSCREEN.C: between tk_screen_give and tk_screen_take */
extern int tk_boxed;                   /* TKMAIN.C: a box or menu drawn over the program since tk_paint;
                                        * tk_progress draws the program again first */
int  tk_menu_items(const TK_Menu *menu, TK_Item *out);   /* TKMENU.C: its items now, TK_MENU_MAX at most */
int  tk_item_cmd(int cmd);             /* TKMAIN.C: an item's command, TK_EXIT_DOS noted and taken off */

#endif
