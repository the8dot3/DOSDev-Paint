/* DLTKG.C: the Learner in a program made with TKG. DLTKG.H says how
 * it is used.
 *
 * This is DLTK.C again, for a screen of pixels: the behaviour is DL's
 * reader (DL.H), and what is here turns TKG's keys and mouse into the
 * reader's actions and draws what the reader says is showing. The
 * layout is still counted in characters (DL lays text out in columns),
 * and each is tkg_cw pixels wide and a row tkg_ch high: 74 columns on
 * 640 x 480, 34 on 320 x 200. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "TKG.H"
#include "DL.H"
#include "DLTKG.H"

static DL_Reader *reader;       /* kept between calls */

static int bx, by, bw, bh;      /* the box, in pixels */
static int tx, ty, tw;          /* the text: its left and top in pixels, its width in characters */
static int nrows;               /* rows of characters inside the box */

/* The box fills the program's own area but for a margin. Inside: half
 * a row under the title, then nrows rows, then a row of keys. */
static void place(void)
{
    int cx, cy, cw, ch;

    tkg_client(&cx, &cy, &cw, &ch);
    bw = tkg_w - 2 * tkg_cw;
    bh = ch - tkg_ch;
    tw = bw / tkg_cw - 4;
    nrows = (bh - 3 * tkg_ch) / tkg_ch;
    if (nrows < 3)
        nrows = 3;
}

/* Rows of a step's text: under the step's line and a blank one. */
static int text_rows(void) { return nrows - 2; }
static int rows(void) { return dl_reader_listing(reader) ? nrows : text_rows(); }
static int row_y(int r) { return ty + r * tkg_ch; }

static unsigned strong(void) { return tkg_colour(TKG_HOT); }

/* The colour of a character, by its row's kind and its own style. */
static unsigned colour(int style, int row)
{
    if (row == DL_ROW_OUTPUT)
        return 0xAAAAAA;                        /* what a program prints: grey on black */
    if (row == DL_ROW_FILE)
        return tkg_colour(TKG_SEL_TEXT);
    if (row == DL_ROW_CODE)
        return style == DL_DEL ? tkg_colour(TKG_DIM) : tkg_colour(TKG_FIELD_TEXT);
    switch (style) {
    case DL_STRONG: case DL_HEAD: case DL_NOTE: return strong();
    case DL_SOFT: case DL_CODE: return tkg_blend(tkg_colour(TKG_BOX_TEXT), strong(), 4);
    default: return tkg_colour(TKG_BOX_TEXT);
    }
}

/* The background of a row that is not plain text. */
static unsigned ground(int row)
{
    return row == DL_ROW_OUTPUT ? 0x000000 : tkg_colour(row == DL_ROW_FILE ? TKG_SEL : TKG_FIELD);
}

static void frame(const char *title, const char *keys)
{
    char t[80];

    snprintf(t, sizeof t, "%.*s", tw > 70 ? 70 : tw, title);
    tkg_dialog(bw, bh, t, &bx, &by);
    tx = bx + 2 * tkg_cw;
    ty = by + tkg_ch + tkg_ch / 2;
    tkg_text_fit(tx, by + bh - tkg_ch - tkg_ch / 2, keys, tkg_colour(TKG_DIM), tw * tkg_cw);
}

static void draw_list(void)
{
    int top = dl_reader_list_top(reader, nrows), n = dl_reader_count(reader), r;
    const DL_Item *now = dl_reader_now(reader);

    frame("Learner", now ? "Enter Read  Esc Back" : "Enter Read  Esc Close");
    for (r = 0; r < nrows && top + r < n; r++) {
        const DL_Item *it = dl_reader_item(reader, top + r);
        int lit = top + r == dl_reader_lit(reader);
        unsigned c = tkg_colour(lit ? TKG_SEL_TEXT : TKG_BOX_TEXT);

        if (it->head) {
            tkg_text_fit(tx, row_y(r), it->title, strong(), tw * tkg_cw);
            continue;
        }
        if (lit)
            tkg_fill(tx, row_y(r), tw * tkg_cw, tkg_ch, tkg_colour(TKG_SEL));
        if (now && !strcmp(it->path, now->path))    /* an arrow: the one being read */
            tkg_text(tx, row_y(r), "\x10", lit ? c : strong());
        tkg_text_fit(tx + 2 * tkg_cw, row_y(r), it->title, c, (tw - 2) * tkg_cw);
    }
    if (top > 0) tkg_text(bx + bw - 2 * tkg_cw, row_y(0), "\x18", tkg_colour(TKG_DIM));
    if (top + nrows < n) tkg_text(bx + bw - 2 * tkg_cw, row_y(nrows - 1), "\x19", tkg_colour(TKG_DIM));
}

static void draw_step(void)
{
    DL_Doc *doc = dl_reader_doc(reader);
    int step = dl_reader_step(reader), steps = dl_steps(doc);
    int n = dl_reader_layout(reader, tw), top = dl_reader_top(reader, text_rows()), r, i, x;
    const char *kind = dl_kind_name(dl_step_kind(doc, step));
    char t[40];

    frame(dl_title(doc)[0] ? dl_title(doc) : dl_reader_now(reader)->title,
          steps > 1 ? "\x1B \x1A Step  C List  Esc Close" : "C List  Esc Close");

    /* The step's own line: what kind it is, then its title. */
    x = tx;
    if (kind[0])
        x = tkg_text(tx, row_y(0), kind, strong()) + 2 * tkg_cw;
    tkg_text_fit(x, row_y(0), dl_step_title(doc, step), tkg_colour(TKG_BOX_TEXT), tx + tw * tkg_cw - x);

    for (r = 0; r < text_rows() && top + r < n; r++) {
        const DL_Line *l = dl_line(doc, top + r);
        int y = row_y(r + 2);

        /* A panel's rows are coloured across the whole width, and a
         * little past it each side, so the panel reads as one block. */
        if (l->row != DL_ROW_TEXT)
            tkg_fill(tx - tkg_cw, y, (tw + 2) * tkg_cw, tkg_ch, ground(l->row));
        /* Characters next to each other in one colour are drawn as
         * one piece of text. */
        for (i = 0; i < l->len; ) {
            char run[200];
            int j = i, m = 0;

            while (j < l->len && l->style[j] == l->style[i] && m < (int)sizeof run - 1)
                run[m++] = (char)l->text[j++];
            run[m] = 0;
            tkg_text(tx + i * tkg_cw, y, run, colour(l->style[i], l->row));
            i = j;
        }
        if (l->more)        /* an arrow: the same line of code, carried on */
            tkg_text(tx - tkg_cw, y, "\x1A", tkg_colour(TKG_DIM));
    }
    if (top > 0) tkg_text(bx + bw - 2 * tkg_cw, row_y(2), "\x18", tkg_colour(TKG_DIM));
    if (top + text_rows() < n) tkg_text(bx + bw - 2 * tkg_cw, row_y(nrows - 1), "\x19", tkg_colour(TKG_DIM));

    snprintf(t, sizeof t, "%d/%d", step + 1, steps);
    tkg_text(bx + bw - 2 * tkg_cw - tkg_text_w(t), by + bh - tkg_ch - tkg_ch / 2, t, tkg_colour(TKG_BOX_TEXT));
}

/* A key as one of the reader's actions; -1 for a key that is none. */
static int action(int k)
{
    switch (k) {
    case TK_UP: return DL_UP;
    case TK_DOWN: return DL_DOWN;
    case TK_PGUP: return DL_PAGE_UP;
    case TK_PGDN: case ' ': return DL_PAGE_DOWN;
    case TK_HOME: return DL_TOP;
    case TK_END: return DL_END;
    case TK_RIGHT: return DL_NEXT;
    case TK_LEFT: case TK_BACKSPACE: return DL_PREV;
    case TK_ENTER: return DL_ENTER;
    case 'c': case 'C': return DL_LIST;
    case TK_ESC: return DL_BACK;
    }
    return -1;
}

/* The mouse, as in DLTK.C: the wheel scrolls; a press outside the box
 * closes it; in the list a press on a document reads it; reading, a
 * press on the title shows the list and one on the keys' row turns the
 * step (the left half back, the right half on). */
static int mouse(void)
{
    int x = tkg_mouse.x, y = tkg_mouse.y;

    if (tkg_mouse.event == TK_WHEEL) {
        dl_reader_scroll(reader, 3 * tkg_mouse.wheel, rows());
        return DL_STAY;
    }
    if (tkg_mouse.event != TK_PRESS || tkg_mouse.button != 1)
        return DL_STAY;
    if (!tkg_in(bx, by, bw, bh))
        return DL_LEAVE;
    if (dl_reader_listing(reader)) {
        if (y >= ty && y < row_y(nrows))
            return dl_reader_pick(reader, dl_reader_list_top(reader, nrows) + (y - ty) / tkg_ch);
    } else if (y < ty) {
        return dl_reader_do(reader, DL_LIST, nrows);
    } else if (y >= row_y(nrows)) {
        dl_reader_step_by(reader, x < bx + bw / 2 ? -1 : 1);
    }
    return DL_STAY;
}

void dl_tkg_learner(const char *folder)
{
    char project[DL_PATH];

    /* The lesson is the project's, wherever in it the work is. */
    dl_project_dir(folder, project);
    if (!reader)
        reader = dl_reader_new(project, getenv("DOSDEV_LEARN"));
    else
        dl_reader_folder(reader, project);
    if (!reader || !dl_reader_start(reader)) {
        tkg_message("Learner", "There is nothing to read here.\n\n"
                               "The Learner shows a project's lesson, its README and notes, and DOSDev's "
                               "tutorials, guides and manuals when the program is started from DOSDev.");
        return;
    }
    for (;;) {
        int k, a, did = DL_STAY;

        place();
        if (dl_reader_listing(reader))
            draw_list();
        else
            draw_step();
        tkg_show();
        k = tkg_key();
        if (k == (TK_ALT | 'L'))        /* the key that opened it closes it */
            break;
        if (k == TK_MOUSE)
            did = mouse();
        else if ((a = action(k)) >= 0)
            did = dl_reader_do(reader, a, rows());
        if (did == DL_LEAVE)
            break;
        if (did == DL_CANT)
            tkg_message("Learner", "That document can't be read: its file is not there, or there is too little memory.");
    }
}

void dl_tkg_done(void)
{
    dl_reader_free(reader);
    reader = NULL;
}
