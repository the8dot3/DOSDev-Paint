/* DOC.H - the picture Paint works on, and everything that can be done
 * to it. Nothing here knows about the screen, the mouse or DOS: it is
 * plain C, so it can be tested on any machine (tests/DOCTEST.C).
 *
 * Part of DOSDev Paint. GPL-2.0-or-later: see LICENSE.
 *
 * A picture is made of frames, all of one size. A frame is w * h bytes,
 * a row after a row; each byte is an ink: a number into the palette,
 * which says what red, green and blue that ink is. Ink 0 is the
 * see-through one. A drawing has one frame; an animation has several.
 *
 * This is how DOS games keep pictures (VGA's 256-colour modes work the
 * same way), and it is why a palette can be changed without touching a
 * pixel.
 */
#ifndef DOC_H
#define DOC_H

#define MAX_W 640
#define MAX_H 480
#define MAX_FRAMES 64
#define MAX_BYTES 2000000L      /* w * h * frames is never more than this */

/* What kind of file the picture belongs to. The two old kinds have
 * fixed rules (16 x 16, the first palette, one frame or four), which
 * the lessons' programs rely on; Paint keeps a picture of those kinds
 * within them. */
enum { KIND_DPP, KIND_PCX, KIND_BMP, KIND_SPRITE, KIND_SHEET };

typedef struct {
    int w, h;                           /* the size of every frame */
    int frames;                         /* how many there are */
    int at;                             /* the one being worked on */
    int colours;                        /* how many inks the palette offers: 16 or 256 */
    int ms;                             /* milliseconds a frame is shown when played */
    int kind;
    unsigned char rgb[256][3];          /* the palette: red, green, blue, 0 to 255 */
    unsigned char *frame[MAX_FRAMES];   /* w * h bytes each */
} Doc;

/* The first palette: the sixteen colours of Paint's sprite files. */
extern const unsigned char first_rgb[16][3];

/* ---- making and ending ---- */
/* A new picture of one clear frame. Returns 0, or -1 (a size out of
 * range, or no memory); d is then unusable but safe to doc_free. */
int  doc_new(Doc *d, int w, int h);
void doc_free(Doc *d);
/* to becomes a copy of from, with frames of its own. to must be freed
 * or never used. Returns 0, or -1 for no memory. */
int  doc_copy(Doc *to, const Doc *from);
/* 1 if a picture of this size and number of frames is allowed. */
int  doc_fits(int w, int h, int frames);

/* ---- pixels (of the frame being worked on) ---- */
int  px_get(const Doc *d, int x, int y);                /* -1 outside the picture */
void px_set(Doc *d, int x, int y, int ink);             /* outside: nothing happens */

/* ---- shapes ---- */
/* Each takes two corners, in any order, and both are part of the shape. */
void draw_line(Doc *d, int x0, int y0, int x1, int y1, int ink);
void draw_box(Doc *d, int x0, int y0, int x1, int y1, int ink, int filled);
void draw_oval(Doc *d, int x0, int y0, int x1, int y1, int ink, int filled);
/* Every pixel of the start's ink that can be reached from it by steps
 * up, down, left and right becomes ink. Returns how many changed. */
long flood(Doc *d, int x, int y, int ink);

/* ---- a piece: a rectangle of pixels taken out of a frame ---- */
typedef struct { int w, h; unsigned char *px; } Piece;
/* Copy the rectangle (cut to the picture) into p. Returns 0, or -1 if
 * it is empty or memory ran out. */
int  piece_take(const Doc *d, int x, int y, int w, int h, Piece *p);
/* Put it down with its top left at x, y. Ink 0 in the piece covers
 * nothing, so a sprite can be laid over a background. */
void piece_put(Doc *d, const Piece *p, int x, int y);
void piece_free(Piece *p);
void piece_flip(Piece *p, int top_bottom);              /* left-right, or top-bottom */
int  piece_turn(Piece *p);                              /* a quarter turn clockwise; 0, or -1 no memory */

/* ---- the whole frame, the whole picture ---- */
void frame_flip(Doc *d, int top_bottom);
/* A quarter turn clockwise. Only a square picture can turn in place:
 * returns -1 for any other, and changes nothing. */
int  frame_turn(Doc *d);
/* A new frame after the one being worked on, clear or a copy of it;
 * it becomes the one worked on. Returns 0, or -1 (too many, no memory). */
int  frame_add(Doc *d, int copy);
/* Take the frame being worked on away. The last one can't go: -1. */
int  frame_delete(Doc *d);
/* Every frame gets the new size. What was there stays at the top left;
 * what no longer fits is cut off. Returns 0, or -1. */
int  doc_resize(Doc *d, int w, int h);

/* ---- undo ---- */
/* Before a change, the picture as it is gets remembered (all of it:
 * simple, and never wrong). Undo swaps the picture with the last one
 * remembered; redo swaps back. Old steps are dropped when there are
 * more than UNDO_STEPS, or more than UNDO_BYTES in all. */
#define UNDO_STEPS 32
#define UNDO_BYTES 6000000L
void undo_remember(const Doc *d);       /* call before changing d */
int  undo_back(Doc *d);                 /* 1 if there was a step to take */
int  undo_again(Doc *d);
/* Give up the change being made: the picture is again as it was last
 * remembered, and that step is gone (there is nothing to redo). */
int  undo_cancel(Doc *d);
/* Forget the step just remembered: the change did not happen after all. */
void undo_forget(void);
void undo_clear(void);
/* A number that is different after every change: the picture is
 * "changed" when this is not what it was when last saved. */
long undo_mark(void);

#endif
