/* UITEST.C - Paint itself, run from start to end on TKG's pretend
 * machine (TKGHOST.C) with scripted keys and mouse; then the files it
 * left are read back and checked. Run in an empty folder.
 * Part of DOSDev Paint. GPL-2.0-or-later: see LICENSE. */
#include <stdio.h>
#include <string.h>
#include "TKG.H"
#include "TKGHOST.H"
#include "DOC.H"
#include "FORMATS.H"
#include "DLTKG.H"

int dp_main(int argc, char **argv);     /* Paint's main, renamed by the Makefile */

static int checks, failures;
static void check(int ok, const char *what)
{
    checks++;
    if (!ok) {
        failures++;
        printf("FAILED: %s\n", what);
    }
}

static void keys(const char *text) { tkg_host_keys(text); }
static void key(int k, int times) { while (times-- > 0) tkg_host_key(k); }

/* The mouse on a pixel of a 16 x 16 sprite on the big screen, where it
 * is shown 24 times its size from 76, 48 (see layout() in MAIN.C). */
static void sprite_mouse(int x, int y, int buttons) { tkg_host_mouse(76 + x * 24 + 12, 48 + y * 24 + 12, buttons); }

static int run(int argc, char **argv)
{
    int rc = dp_main(argc, argv);
    check(tkg_host_left() == 0, "every step of the script was used");
    return rc;
}

int main(void)
{
    char *plain[] = { "DP", NULL }, *sheet[] = { "DP", "/SHEET", NULL }, *named[] = { "DP", "CAT.DPP", NULL };
    char *batch[] = { "DP", "/EXPORT", NULL }, *batch2[] = { "DP", "CAT.DPP", "/EXPORT", NULL };
    Doc d;
    FILE *f;

    /* 1. The lessons' way: DP in a project folder, draw, E. */
    check(run(2, batch) == 1, "1: DP /EXPORT without a HERO.SPR ends with 1");
    tkg_host_reset();
    sprite_mouse(2, 3, 1);                              /* the left button: ink 9 */
    sprite_mouse(4, 3, 1);                              /* dragged: three pixels */
    sprite_mouse(4, 3, 0);
    sprite_mouse(3, 3, 2);                              /* the right button rubs the middle one out */
    sprite_mouse(3, 3, 0);
    key(TK_DOWN, 4);                                    /* the cursor was at 3, 3: now 3, 7 */
    keys("5 ");                                         /* ink 5, Space */
    key(TK_RIGHT, 1);
    keys(" x");                                         /* drawn, and rubbed out again */
    keys("e");
    key(TK_ALT | 'X', 1);
    check(run(1, plain) == 0, "1: the exit code is 0");
    check(pic_load(&d, "HERO.SPR") == NULL, "1: E saved HERO.SPR");
    check(px_get(&d, 2, 3) == 9 && px_get(&d, 3, 3) == 0 && px_get(&d, 4, 3) == 9, "1: the mouse draws, drags and rubs out");
    check(px_get(&d, 3, 7) == 5 && px_get(&d, 4, 7) == 0, "1: the arrows, a digit, Space and X");
    doc_free(&d);
    check((f = fopen("HERO.H", "rb")) != NULL, "1: E made HERO.H");
    if (f) fclose(f);
    check(run(2, batch) == 0, "1: DP /EXPORT makes the header again");

    /* 2. Undo, a fill, a flip; leaving with changes asks. */
    tkg_host_reset();
    keys("u");                                          /* nothing to undo: no harm */
    keys("f");                                          /* fill from 0, 0 with ink 9: everything clear */
    keys("u");
    keys("h");                                          /* 2, 3 goes to 13, 3 */
    key(TK_ESC, 1);                                     /* leave: "changes aren't saved" */
    keys("s");                                          /* Save */
    check(run(1, plain) == 0, "2: Esc, then Save, leaves");
    check(pic_load(&d, "HERO.SPR") == NULL && px_get(&d, 13, 3) == 9 && px_get(&d, 2, 3) == 0 && px_get(&d, 0, 0) == 0,
          "2: the fill was undone, the flip was saved");
    doc_free(&d);

    /* 3. The sheet: four frames, D copies to the next, N and B move. */
    tkg_host_reset();
    keys(" d");                                         /* a dot in frame 1, copied to frame 2 */
    key(TK_RIGHT, 1);
    keys(" nn");                                        /* a second dot in frame 2; on to frame 4 */
    keys("3 b");                                        /* ink 3 in frame 4; back to frame 3 */
    key(TK_INS, 1);                                     /* a fifth frame: refused, with a message */
    key(TK_ENTER, 1);
    keys("e");
    key(TK_ALT | 'X', 1);
    check(run(2, sheet) == 0, "3: the sheet ran to its end");
    check(pic_load(&d, "SHEET.ANI") == NULL && d.frames == 4, "3: SHEET.ANI has four frames");
    check(d.frame[0][0] == 9 && d.frame[0][1] == 0 && d.frame[1][0] == 9 && d.frame[1][1] == 9 && d.frame[2][1] == 0
          && d.frame[3][1] == 3, "3: D copied the frame; N and B chose where the dots went");
    doc_free(&d);
    check((f = fopen("SHEET.H", "rb")) != NULL, "3: E made SHEET.H");
    if (f) fclose(f);

    /* 4. A picture of its own: a new name, shapes by keys, a piece cut
     * and pasted, a new size, more frames, 256 colours, a header. */
    tkg_host_reset();
    keys("w ");                                         /* Box: one corner at 0, 0 */
    key(TK_RIGHT, 5);
    key(TK_DOWN, 3);
    keys(" ");                                          /* the other at 5, 3 */
    key(TK_CTRL | 'A', 1);
    key(TK_CTRL | 'C', 1);
    key(TK_ESC, 1);                                     /* nothing marked any more */
    key(TK_CTRL | TK_RIGHT, 2);
    key(TK_CTRL | TK_DOWN, 2);                          /* the cursor at 21, 19 */
    key(TK_CTRL | 'V', 1);                              /* the piece is 32 wide: it is put at 0, 0 ... */
    key(TK_DOWN, 10);                                   /* ... and moved ten down */
    key(TK_ENTER, 1);
    key(TK_F10, 1);                                     /* Image > Size */
    key(TK_RIGHT, 3);
    key(TK_ENTER, 1);
    keys("40 x 20");
    key(TK_ENTER, 1);
    keys("d");                                          /* a second frame, a copy */
    key(TK_F10, 1);                                     /* Image > 256 colours */
    key(TK_RIGHT, 3);
    key(TK_DOWN, 1);
    key(TK_ENTER, 1);
    keys("ccccccccc");                                  /* ink 9 + 9 = 18 */
    key(TK_CTRL | TK_RIGHT, 4);                         /* the cursor stops at the edge: 39, 19 */
    keys(" ");                                          /* Paste left the Select tool on: this begins a marking */
    keys("k ");                                         /* the pen gives that up, and Space draws */
    keys("e");
    key(TK_ALT | 'X', 1);
    check(run(2, named) == 0, "4: a named picture ran to its end");
    check(pic_load(&d, "CAT.DPP") == NULL && d.w == 40 && d.h == 20 && d.frames == 2 && d.colours == 256, "4: CAT.DPP: its size, frames, colours");
    d.at = 0;
    check(px_get(&d, 0, 0) == 9 && px_get(&d, 5, 3) == 9 && px_get(&d, 2, 2) == 0 && px_get(&d, 6, 0) == 0, "4: a box by Space and the arrows");
    check(px_get(&d, 0, 10) == 9 && px_get(&d, 5, 13) == 9 && px_get(&d, 2, 12) == 0, "4: the piece pasted and moved by the arrows");
    d.at = 1;
    check(px_get(&d, 0, 10) == 9 && px_get(&d, 39, 19) == 18, "4: the copied frame, and ink 18 in it");
    doc_free(&d);
    check((f = fopen("CAT.H", "rb")) != NULL, "4: E made CAT.H");
    if (f) fclose(f);
    check(run(3, batch2) == 0, "4: DP CAT.DPP /EXPORT");

    /* 5: the Learner, over Paint: the folder's lesson, a step on, and the place kept */
    {
        FILE *lf = fopen("LESSON.MD", "wb");
        char line[80] = "";
        fputs("# Sprites\n\n## Idea: One\n\nfirst\n\n## Build: Two\n\nsecond\n\n## Three\n\nthird\n", lf);
        fclose(lf);
        lf = fopen("project.ini", "wb");                /* this folder is the project: DL looks no higher */
        fclose(lf);
        tkg_host_reset();
        key(TK_ALT | 'L', 1);
        key(TK_RIGHT, 2);                               /* step 3 */
        key(TK_LEFT, 1);                                /* back to 2 */
        keys("c");                                      /* the list */
        key(TK_ESC, 1);                                 /* back to the lesson */
        key(TK_ALT | 'L', 1);                           /* closes */
        key(TK_F10, 1);                                 /* Help > The Learner opens it again ... */
        key(TK_LEFT, 1);
        key(TK_DOWN, 1);
        key(TK_ENTER, 1);
        key(TK_ESC, 1);                                 /* ... and Esc closes */
        key(TK_ALT | 'X', 1);
        check(run(1, plain) == 0, "5: the Learner opened, was read and closed");
        lf = fopen("LESSON.PLC", "rb");
        if (lf) {
            if (!fgets(line, sizeof line, lf))
                line[0] = 0;
            fclose(lf);
        }
        check(!strcmp(line, "LESSON.MD 1 2\n"), "5: the place is kept: step 2, having reached 3");
        dl_tkg_done();
    }

    printf("Paint: %d checks, %d failed\n", checks, failures);
    return failures != 0;
}
