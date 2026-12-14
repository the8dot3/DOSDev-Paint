/* DOCTEST.C - tests of the picture (DOC.C) and its files (FORMATS.C),
 * on Linux. Run in an empty folder: it writes files there.
 * Part of DOSDev Paint. GPL-2.0-or-later: see LICENSE. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "DOC.H"
#include "FORMATS.H"

static int checks, failures;
static void check(int ok, const char *what)
{
    checks++;
    if (!ok) {
        failures++;
        printf("FAILED: %s\n", what);
    }
}

static long count(const Doc *d, int ink)
{
    long n = 0, i;
    for (i = 0; i < (long)d->w * d->h; i++)
        n += d->frame[d->at][i] == ink;
    return n;
}

static int same(const Doc *a, const Doc *b)
{
    int f;
    if (a->w != b->w || a->h != b->h || a->frames != b->frames || a->colours != b->colours)
        return 0;
    if (memcmp(a->rgb, b->rgb, (size_t)a->colours * 3))
        return 0;
    for (f = 0; f < a->frames; f++)
        if (memcmp(a->frame[f], b->frame[f], (size_t)a->w * a->h))
            return 0;
    return 1;
}

static void shapes(void)
{
    Doc d;
    int x, y, ok;
    check(doc_new(&d, 20, 20) == 0 && d.frames == 1 && d.colours == 16 && count(&d, 0) == 400, "a new picture is clear");
    check(!doc_fits(0, 5, 1) && !doc_fits(641, 5, 1) && !doc_fits(5, 481, 1) && !doc_fits(640, 480, 64)
          && doc_fits(640, 480, 6) && doc_fits(16, 16, 64), "the limits on size and frames");
    px_set(&d, -1, 0, 5);
    px_set(&d, 20, 0, 5);
    px_set(&d, 0, 20, 5);
    check(count(&d, 0) == 400 && px_get(&d, -1, 0) == -1 && px_get(&d, 0, 20) == -1, "nothing is drawn or read outside");
    draw_line(&d, 2, 3, 12, 8, 1);
    check(px_get(&d, 2, 3) == 1 && px_get(&d, 12, 8) == 1 && count(&d, 1) == 11, "a line has both ends and one pixel a column");
    memset(d.frame[0], 0, 400);
    draw_line(&d, 5, 5, 5, 5, 1);
    draw_line(&d, 7, 2, 7, 9, 2);
    check(count(&d, 1) == 1 && count(&d, 2) == 8, "a line of one point, and one straight down");
    memset(d.frame[0], 0, 400);
    draw_box(&d, 14, 9, 3, 2, 2, 0);                    /* corners in the "wrong" order */
    check(count(&d, 2) == 2 * 12 + 2 * 8 - 4 && px_get(&d, 3, 2) == 2 && px_get(&d, 14, 9) == 2 && px_get(&d, 5, 5) == 0,
          "a box's outline");
    draw_box(&d, 3, 2, 14, 9, 3, 1);
    check(count(&d, 3) == 12 * 8, "a solid box");
    memset(d.frame[0], 0, 400);
    draw_oval(&d, 0, 0, 19, 19, 4, 0);
    check(px_get(&d, 9, 0) == 4 && px_get(&d, 0, 9) == 4 && px_get(&d, 19, 10) == 4 && px_get(&d, 10, 19) == 4
          && px_get(&d, 0, 0) == 0 && px_get(&d, 10, 10) == 0, "an oval touches its box's four sides, not its corners");
    ok = 1;
    for (y = 0; y < 20; y++)
        for (x = 0; x < 20; x++)
            if (px_get(&d, x, y) != px_get(&d, 19 - x, y) || px_get(&d, x, y) != px_get(&d, x, 19 - y))
                ok = 0;
    check(ok, "an oval is the same left and right, top and bottom");
    check(flood(&d, 10, 10, 5) > 250 && px_get(&d, 0, 0) == 0 && count(&d, 4) > 40, "an oval's outline holds a fill in");
    memset(d.frame[0], 0, 400);
    draw_oval(&d, 0, 0, 19, 19, 4, 1);
    check(count(&d, 4) > 290 && count(&d, 4) < 340, "a solid oval covers about pi/4 of its box");
    draw_oval(&d, 3, 3, 3, 3, 6, 0);
    draw_oval(&d, 5, 5, 9, 5, 6, 0);
    draw_oval(&d, -30, -30, 50, 50, 7, 0);              /* far off the picture: nothing breaks */
    check(px_get(&d, 3, 3) == 6 && px_get(&d, 7, 5) == 6, "ovals of one pixel and of one row");
    memset(d.frame[0], 0, 400);
    check(flood(&d, 0, 0, 9) == 400 && flood(&d, 0, 0, 9) == 0 && flood(&d, -1, 0, 3) == 0, "a fill of everything, of nothing, from outside");
    doc_free(&d);
}

static void pieces(void)
{
    Doc d;
    Piece p;
    int i;
    doc_new(&d, 8, 8);
    for (i = 0; i < 64; i++)
        d.frame[0][i] = (unsigned char)(i % 15 + 1);
    check(piece_take(&d, 1, 2, 3, 2, &p) == 0 && p.w == 3 && p.h == 2 && p.px[0] == d.frame[0][17] && p.px[5] == d.frame[0][27],
          "a piece is the rectangle's pixels");
    piece_turn(&p);
    check(p.w == 2 && p.h == 3 && p.px[1] == d.frame[0][17] && p.px[0] == d.frame[0][25] && p.px[5] == d.frame[0][19],
          "a quarter turn: the top row is now the right column");
    piece_turn(&p); piece_turn(&p); piece_turn(&p);
    check(p.w == 3 && p.px[0] == d.frame[0][17] && p.px[5] == d.frame[0][27], "four turns are none");
    piece_flip(&p, 0);
    check(p.px[0] == d.frame[0][19] && p.px[2] == d.frame[0][17], "a flip left to right");
    piece_flip(&p, 0);
    piece_flip(&p, 1);
    check(p.px[0] == d.frame[0][25], "a flip top to bottom");
    p.px[0] = 0;                                        /* see-through */
    piece_put(&d, &p, 6, 7);
    check(d.frame[0][63] != 0 && d.frame[0][62] == (unsigned char)(62 % 15 + 1), "a piece put down over the edge is cut; ink 0 covers nothing");
    piece_free(&p);
    check(piece_take(&d, 8, 0, 3, 3, &p) != 0 && piece_take(&d, -2, -2, 4, 4, &p) == 0 && p.w == 2 && p.h == 2,
          "a piece is cut to the picture");
    piece_free(&p);
    check(frame_turn(&d) == 0 && d.frame[0][7] == 1, "a square frame turns");
    doc_resize(&d, 8, 4);
    check(frame_turn(&d) == -1, "a frame that isn't square doesn't");
    doc_free(&d);
}

static void frames_and_undo(void)
{
    Doc d;
    long mark;
    doc_new(&d, 4, 4);
    undo_clear();
    mark = undo_mark();
    px_set(&d, 1, 1, 7);
    check(frame_add(&d, 1) == 0 && d.frames == 2 && d.at == 1 && px_get(&d, 1, 1) == 7, "a copied frame");
    check(frame_add(&d, 0) == 0 && d.frames == 3 && d.at == 2 && px_get(&d, 1, 1) == 0, "a clear frame");
    d.at = 0;
    check(frame_delete(&d) == 0 && d.frames == 2 && px_get(&d, 1, 1) == 7, "a frame deleted: the next takes its place");
    frame_delete(&d);
    check(frame_delete(&d) == -1 && d.frames == 1, "the last frame can't be deleted");
    px_set(&d, 3, 3, 2);
    check(doc_resize(&d, 6, 2) == 0 && d.w == 6 && px_get(&d, 1, 1) == 0 && px_get(&d, 5, 1) == 0, "a new size: what fits is kept");
    doc_resize(&d, 4, 4);
    memset(d.frame[0], 0, 16);

    undo_remember(&d);
    px_set(&d, 0, 0, 1);
    undo_remember(&d);
    px_set(&d, 1, 0, 2);
    check(undo_mark() != mark, "a change moves the mark");
    check(undo_back(&d) && px_get(&d, 1, 0) == 0 && px_get(&d, 0, 0) == 1, "undo takes the last change away");
    check(undo_back(&d) && px_get(&d, 0, 0) == 0 && undo_mark() == mark, "undo to the start gives the first mark back");
    check(!undo_back(&d), "nothing more to undo");
    check(undo_again(&d) && undo_again(&d) && px_get(&d, 1, 0) == 2 && !undo_again(&d), "redo brings both back");
    undo_back(&d);
    undo_remember(&d);
    px_set(&d, 3, 3, 3);
    check(!undo_again(&d), "a new change ends redo");
    undo_remember(&d);
    px_set(&d, 2, 2, 9);
    check(undo_cancel(&d) && px_get(&d, 2, 2) == 0 && px_get(&d, 3, 3) == 3 && !undo_again(&d), "a change given up leaves nothing to redo");
    undo_remember(&d);
    frame_add(&d, 0);
    doc_resize(&d, 9, 9);
    check(undo_back(&d) && d.frames == 1 && d.w == 4, "undo takes frames and size back too");
    undo_clear();
    doc_free(&d);
}

static void files(void)
{
    Doc d, r;
    char made[40];
    int i, f;
    FILE *file;
    doc_new(&d, 13, 7);                                 /* odd sizes: rows are padded in PCX and BMP */
    d.colours = 256;
    d.ms = 90;
    frame_add(&d, 0);
    frame_add(&d, 0);
    for (f = 0; f < 3; f++)
        for (i = 0; i < 13 * 7; i++)
            d.frame[f][i] = (unsigned char)(i * 3 + f * 50 + (i % 5 == 0 ? 200 : 0));   /* some above 191, some runs */
    d.rgb[200][0] = 1; d.rgb[200][1] = 2; d.rgb[200][2] = 3;
    d.at = 1;
    check(pic_save(&d, "A.DPP") == NULL && pic_load(&r, "A.DPP") == NULL && same(&d, &r) && r.ms == 90, ".DPP keeps everything");
    doc_free(&r);
    check(pic_save(&d, "A.PCX") == NULL && pic_load(&r, "A.PCX") == NULL && r.frames == 1 && r.w == 13 && r.h == 7
          && !memcmp(r.frame[0], d.frame[1], 13 * 7) && !memcmp(r.rgb, d.rgb, 768), ".PCX keeps the frame worked on and the palette");
    doc_free(&r);
    check(pic_save(&d, "A.BMP") == NULL && pic_load(&r, "A.BMP") == NULL && r.frames == 1 && r.w == 13 && r.h == 7
          && !memcmp(r.frame[0], d.frame[1], 13 * 7) && !memcmp(r.rgb, d.rgb, 768), ".BMP keeps the frame worked on and the palette");
    doc_free(&r);
    check(pic_save(&d, "A.GIF") != NULL && pic_save(&d, "A") != NULL && pic_load(&r, "A.GIF") != NULL, "an ending Paint doesn't know is refused");
    file = fopen("B.DPP", "wb");
    fwrite("DPP1\x0d\0\x07\0\x03\0\0\x01\x5a\0\0\0", 1, 16, file);
    fclose(file);
    check(pic_load(&r, "B.DPP") != NULL && pic_load(&r, "NONE.DPP") != NULL, "a cut-off picture and a missing one are refused");

    check(pic_export(&d, "A.DPP", made) == NULL && !strcmp(made, "A.H"), "a header is made beside the picture");
    {
        static char text[20000];
        size_t n;
        file = fopen("A.H", "rb");
        n = fread(text, 1, sizeof text - 1, file);
        fclose(file);
        text[n] = 0;
        check(strstr(text, "enum { a_w = 13, a_h = 7, a_frames = 3, a_ms = 90 };") && strstr(text, "a_rgb[256][3]")
              && strstr(text, "a[3][7][13]") && strstr(text, "{  1,  2,  3},"), "the header names the size, the palette and the frames");
    }
    file = fopen("MINE.H", "wb");
    fputs("/* my own */\n", file);
    fclose(file);
    check(pic_export(&d, "MINE.DPP", made) != NULL, "a header Paint didn't make is left alone");
    doc_free(&d);

    /* The first Paint's files. */
    check(pic_load(&d, "HERO.SPR") == NULL && d.w == 16 && d.frames == 1 && d.kind == KIND_SPRITE, "a missing HERO.SPR starts a clear sprite");
    px_set(&d, 3, 4, 9);
    check(pic_save(&d, "HERO.SPR") == NULL && pic_load(&r, "hero.spr") == NULL && px_get(&r, 3, 4) == 9, "HERO.SPR is saved and read again");
    doc_free(&r);
    check(pic_export(&d, "HERO.SPR", made) == NULL && !strcmp(made, "HERO.H"), "HERO.H is made by the first Paint's code");
    px_set(&d, 0, 0, 77);
    check(pic_save(&d, "HERO.SPR") != NULL, "an ink above 15 can't go into HERO.SPR");
    px_set(&d, 0, 0, 0);
    d.rgb[1][0] = 99;
    check(old_rules(&d, KIND_SPRITE) != NULL, "nor a changed palette");
    doc_free(&d);
    check(pic_load(&d, "SHEET.ANI") == NULL && d.frames == 4 && d.kind == KIND_SHEET, "a missing SHEET.ANI starts four clear frames");
    d.at = 2;
    px_set(&d, 15, 15, 5);
    check(pic_save(&d, "SHEET.ANI") == NULL && pic_load(&r, "SHEET.ANI") == NULL && r.frame[2][255] == 5 && r.frame[1][255] == 0,
          "SHEET.ANI is saved and read again");
    doc_free(&r);
    frame_add(&d, 0);
    check(pic_save(&d, "SHEET.ANI") != NULL, "five frames can't go into SHEET.ANI");
    doc_free(&d);
}

int main(void)
{
    shapes();
    pieces();
    frames_and_undo();
    files();
    printf("DOC and FORMATS: %d checks, %d failed\n", checks, failures);
    return failures != 0;
}
