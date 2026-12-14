/* DOC.C - the picture, and what can be done to it. DOC.H says what
 * each call is for; the comments here say how it is done.
 *
 * Part of DOSDev Paint. GPL-2.0-or-later: see LICENSE.
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "DOC.H"

const unsigned char first_rgb[16][3] = {
    {0,0,0}, {24,24,46}, {53,48,90}, {96,76,138},
    {166,113,207}, {244,156,202}, {232,72,87}, {255,142,69},
    {255,219,108}, {255,247,226}, {123,225,230}, {44,165,204},
    {52,94,167}, {42,118,102}, {100,194,116}, {198,236,132}
};

/* ---- making and ending -------------------------------------------------------- */

int doc_fits(int w, int h, int frames)
{
    return w >= 1 && w <= MAX_W && h >= 1 && h <= MAX_H && frames >= 1 && frames <= MAX_FRAMES
        && (long)w * h * frames <= MAX_BYTES;
}

/* The palette a new picture starts with: the first sixteen, then (for
 * a picture that uses 256) a ramp of greys and a cube of colours, so
 * that every ink is something to begin with. */
static void first_palette(Doc *d)
{
    int i;
    memcpy(d->rgb, first_rgb, sizeof first_rgb);
    for (i = 16; i < 40; i++)                           /* 24 greys */
        d->rgb[i][0] = d->rgb[i][1] = d->rgb[i][2] = (unsigned char)((i - 16) * 255 / 23);
    for (i = 40; i < 256; i++) {                        /* 6 x 6 x 6 colours */
        int n = i - 40;
        d->rgb[i][0] = (unsigned char)(n / 36 * 51);
        d->rgb[i][1] = (unsigned char)(n / 6 % 6 * 51);
        d->rgb[i][2] = (unsigned char)(n % 6 * 51);
    }
}

int doc_new(Doc *d, int w, int h)
{
    memset(d, 0, sizeof *d);
    if (!doc_fits(w, h, 1))
        return -1;
    d->w = w;
    d->h = h;
    d->frames = 1;
    d->colours = 16;
    d->ms = 150;
    d->kind = KIND_DPP;
    first_palette(d);
    d->frame[0] = calloc((size_t)w * h, 1);             /* calloc: every byte 0, the clear ink */
    return d->frame[0] ? 0 : -1;
}

void doc_free(Doc *d)
{
    int i;
    for (i = 0; i < MAX_FRAMES; i++) {
        free(d->frame[i]);
        d->frame[i] = NULL;
    }
    d->frames = 0;
}

int doc_copy(Doc *to, const Doc *from)
{
    int i;
    *to = *from;                                        /* the numbers and the palette */
    memset(to->frame, 0, sizeof to->frame);             /* but not the other's frames */
    for (i = 0; i < from->frames; i++) {
        to->frame[i] = malloc((size_t)from->w * from->h);
        if (!to->frame[i]) {
            doc_free(to);
            return -1;
        }
        memcpy(to->frame[i], from->frame[i], (size_t)from->w * from->h);
    }
    return 0;
}

/* ---- pixels ------------------------------------------------------------------- */

int px_get(const Doc *d, int x, int y)
{
    if (x < 0 || y < 0 || x >= d->w || y >= d->h)
        return -1;
    return d->frame[d->at][y * d->w + x];
}

void px_set(Doc *d, int x, int y, int ink)
{
    if (x >= 0 && y >= 0 && x < d->w && y < d->h)
        d->frame[d->at][y * d->w + x] = (unsigned char)ink;
}

/* ---- shapes ------------------------------------------------------------------- */

static void order(int *a, int *b)
{
    if (*a > *b) {
        int t = *a;
        *a = *b;
        *b = t;
    }
}

/* A row of pixels from x0 to x1. */
static void span(Doc *d, int x0, int x1, int y, int ink)
{
    for (; x0 <= x1; x0++)
        px_set(d, x0, y, ink);
}

/* Bresenham's line. Walking from one end to the other, err keeps how
 * far the true line has drifted from the pixel we are on, in both
 * directions at once; whenever it has drifted more than half a pixel
 * one way, we step that way. Only whole numbers are used. */
void draw_line(Doc *d, int x0, int y0, int x1, int y1, int ink)
{
    int dx = abs(x1 - x0), dy = -abs(y1 - y0);
    int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    for (;;) {
        int e2 = 2 * err;
        px_set(d, x0, y0, ink);
        if (x0 == x1 && y0 == y1)
            break;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

void draw_box(Doc *d, int x0, int y0, int x1, int y1, int ink, int filled)
{
    int y;
    order(&x0, &x1);
    order(&y0, &y1);
    for (y = y0; y <= y1; y++) {
        if (filled || y == y0 || y == y1)
            span(d, x0, x1, y, ink);
        else {
            px_set(d, x0, y, ink);
            px_set(d, x1, y, ink);
        }
    }
}

/* An oval that just fits the box between the two corners.
 *
 * For each row we ask how far left and right the oval reaches there.
 * An oval is a circle stretched: with a its half width and b its half
 * height, a point is inside when (x/a)^2 + (y/b)^2 <= 1, so on row y
 * the reach is a * sqrt(1 - (y/b)^2). Pixels have a size, so half a
 * pixel is added to a and b: the oval then touches the box's edges.
 *
 * Filled, each row is drawn whole. As an outline, a row draws from its
 * own reach inward to where the row beyond it (the one nearer the top
 * or bottom) ended, so the outline has no gaps where it runs flat. */
void draw_oval(Doc *d, int x0, int y0, int x1, int y1, int ink, int filled)
{
    enum { ROWS = 3 * MAX_H };          /* room for an oval dragged well off the picture */
    static int left[ROWS], right[ROWS];
    double a, b, cx, cy;
    int y, n;
    order(&x0, &x1);
    order(&y0, &y1);
    n = y1 - y0 + 1;
    if (n > ROWS)
        return;
    a = (x1 - x0) / 2.0 + 0.5;
    b = (y1 - y0) / 2.0 + 0.5;
    cx = (x0 + x1) / 2.0;
    cy = (y0 + y1) / 2.0;
    for (y = 0; y < n; y++) {
        double t = (y0 + y - cy) / b;
        double reach = a * sqrt(1.0 - t * t);
        left[y] = (int)ceil(cx - reach);
        right[y] = (int)floor(cx + reach);
        if (left[y] > right[y])                         /* a sliver: one pixel at least */
            left[y] = right[y] = (int)(cx + 0.5);
    }
    for (y = 0; y < n; y++) {
        int beyond = y < n / 2 ? y - 1 : y + 1;         /* the row further from the middle */
        if (filled || beyond < 0 || beyond >= n) {
            span(d, left[y], right[y], y0 + y, ink);
        } else {
            int l = left[beyond] - 1, r = right[beyond] + 1;
            if (l < left[y]) l = left[y];
            if (r > right[y]) r = right[y];
            span(d, left[y], l, y0 + y, ink);
            span(d, r, right[y], y0 + y, ink);
        }
    }
}

/* Flood fill. A list of pixels still to look at (todo) starts with the
 * one pressed. Each time round, one is taken off, and each of its four
 * neighbours that still has the old ink is painted and put on the list.
 * A pixel is painted when it goes on the list, so it never goes on
 * twice, and the list never needs more room than the frame has pixels. */
long flood(Doc *d, int x, int y, int ink)
{
    static const int step[4][2] = { {1, 0}, {-1, 0}, {0, 1}, {0, -1} };
    int old = px_get(d, x, y), i;
    long n = 0, count = 0;
    short *todo;
    if (old < 0 || old == ink)
        return 0;
    todo = malloc((size_t)d->w * d->h * 2 * sizeof *todo);
    if (!todo)
        return 0;
    px_set(d, x, y, ink);
    todo[0] = (short)x;
    todo[1] = (short)y;
    n = count = 1;
    while (n > 0) {
        n--;
        x = todo[n * 2];
        y = todo[n * 2 + 1];
        for (i = 0; i < 4; i++) {
            int nx = x + step[i][0], ny = y + step[i][1];
            if (px_get(d, nx, ny) == old) {
                px_set(d, nx, ny, ink);
                todo[n * 2] = (short)nx;
                todo[n * 2 + 1] = (short)ny;
                n++;
                count++;
            }
        }
    }
    free(todo);
    return count;
}

/* ---- a piece ------------------------------------------------------------------ */

int piece_take(const Doc *d, int x, int y, int w, int h, Piece *p)
{
    int row;
    p->px = NULL;
    if (x < 0) { w += x; x = 0; }                       /* cut to the picture */
    if (y < 0) { h += y; y = 0; }
    if (x + w > d->w) w = d->w - x;
    if (y + h > d->h) h = d->h - y;
    if (w <= 0 || h <= 0)
        return -1;
    p->px = malloc((size_t)w * h);
    if (!p->px)
        return -1;
    p->w = w;
    p->h = h;
    for (row = 0; row < h; row++)
        memcpy(p->px + row * w, d->frame[d->at] + (y + row) * d->w + x, (size_t)w);
    return 0;
}

void piece_put(Doc *d, const Piece *p, int x, int y)
{
    int i, j;
    for (j = 0; j < p->h; j++)
        for (i = 0; i < p->w; i++)
            if (p->px[j * p->w + i])
                px_set(d, x + i, y + j, p->px[j * p->w + i]);
}

void piece_free(Piece *p)
{
    free(p->px);
    p->px = NULL;
    p->w = p->h = 0;
}

void piece_flip(Piece *p, int top_bottom)
{
    int x, y;
    for (y = 0; y < (top_bottom ? p->h / 2 : p->h); y++)
        for (x = 0; x < (top_bottom ? p->w : p->w / 2); x++) {
            unsigned char *a = &p->px[y * p->w + x];
            unsigned char *b = top_bottom ? &p->px[(p->h - 1 - y) * p->w + x] : &p->px[y * p->w + p->w - 1 - x];
            unsigned char t = *a;
            *a = *b;
            *b = t;
        }
}

/* A quarter turn clockwise: the top row becomes the right column. The
 * pixel at (x, y) goes to (h - 1 - y, x), in a piece h wide and w high. */
int piece_turn(Piece *p)
{
    unsigned char *to = malloc((size_t)p->w * p->h);
    int x, y, t;
    if (!to)
        return -1;
    for (y = 0; y < p->h; y++)
        for (x = 0; x < p->w; x++)
            to[x * p->h + (p->h - 1 - y)] = p->px[y * p->w + x];
    free(p->px);
    p->px = to;
    t = p->w;
    p->w = p->h;
    p->h = t;
    return 0;
}

/* ---- the whole frame, the whole picture ----------------------------------------- */

/* The frame being worked on, seen as a piece: the same bytes, not a copy. */
static Piece whole(Doc *d)
{
    Piece p;
    p.w = d->w;
    p.h = d->h;
    p.px = d->frame[d->at];
    return p;
}

void frame_flip(Doc *d, int top_bottom)
{
    Piece p = whole(d);
    piece_flip(&p, top_bottom);
}

int frame_turn(Doc *d)
{
    Piece p = whole(d);
    if (d->w != d->h || piece_turn(&p) != 0)
        return -1;
    d->frame[d->at] = p.px;                             /* piece_turn made a new block */
    return 0;
}

int frame_add(Doc *d, int copy)
{
    unsigned char *f;
    int i;
    if (!doc_fits(d->w, d->h, d->frames + 1))
        return -1;
    f = calloc((size_t)d->w * d->h, 1);
    if (!f)
        return -1;
    if (copy)
        memcpy(f, d->frame[d->at], (size_t)d->w * d->h);
    for (i = d->frames; i > d->at + 1; i--)             /* the later frames move up one */
        d->frame[i] = d->frame[i - 1];
    d->frame[++d->at] = f;
    d->frames++;
    return 0;
}

int frame_delete(Doc *d)
{
    int i;
    if (d->frames < 2)
        return -1;
    free(d->frame[d->at]);
    for (i = d->at; i < d->frames - 1; i++)
        d->frame[i] = d->frame[i + 1];
    d->frame[--d->frames] = NULL;
    if (d->at >= d->frames)
        d->at = d->frames - 1;
    return 0;
}

int doc_resize(Doc *d, int w, int h)
{
    unsigned char *made[MAX_FRAMES];
    int i, y, keep_w = w < d->w ? w : d->w, keep_h = h < d->h ? h : d->h;
    if (!doc_fits(w, h, d->frames))
        return -1;
    /* All the new frames are made first, so that running out of memory
     * half way leaves the picture as it was. */
    for (i = 0; i < d->frames; i++) {
        made[i] = calloc((size_t)w * h, 1);
        if (!made[i]) {
            while (i-- > 0)
                free(made[i]);
            return -1;
        }
        for (y = 0; y < keep_h; y++)
            memcpy(made[i] + y * w, d->frame[i] + y * d->w, (size_t)keep_w);
    }
    for (i = 0; i < d->frames; i++) {
        free(d->frame[i]);
        d->frame[i] = made[i];
    }
    d->w = w;
    d->h = h;
    return 0;
}

/* ---- undo --------------------------------------------------------------------- */

/* Two piles of whole pictures: the past (what undo goes back to) and
 * the future (what redo goes forward to, after an undo). Each picture
 * carries its mark, the number undo_mark gave while it was current. */
typedef struct { Doc doc; long mark; } Step;
static Step past[UNDO_STEPS], future[UNDO_STEPS];
static int npast, nfuture;
static long mark_now, mark_last;

static long bytes_of(const Doc *d) { return (long)d->w * d->h * d->frames; }

static void drop_future(void)
{
    while (nfuture > 0)
        doc_free(&future[--nfuture].doc);
}

static void drop_oldest(void)
{
    doc_free(&past[0].doc);
    memmove(past, past + 1, (size_t)--npast * sizeof past[0]);
}

void undo_remember(const Doc *d)
{
    long total = bytes_of(d);
    int i;
    for (i = 0; i < npast; i++)
        total += bytes_of(&past[i].doc);
    while (npast > 0 && (npast == UNDO_STEPS || total > UNDO_BYTES)) {
        total -= bytes_of(&past[0].doc);
        drop_oldest();
    }
    drop_future();                                      /* a new change: nothing to redo any more */
    if (doc_copy(&past[npast].doc, d) == 0)
        past[npast++].mark = mark_now;
    mark_now = ++mark_last;
}

/* Undo and redo are the same move between two piles. */
static int swap_step(Doc *d, Step *from, int *nfrom, Step *to, int *nto)
{
    if (*nfrom == 0 || *nto == UNDO_STEPS)
        return 0;
    to[*nto].doc = *d;                                  /* the picture as it is goes on one pile */
    to[(*nto)++].mark = mark_now;
    *d = from[--*nfrom].doc;                            /* and the top of the other becomes the picture */
    mark_now = from[*nfrom].mark;
    memset(&from[*nfrom], 0, sizeof from[0]);
    return 1;
}

int undo_back(Doc *d) { return swap_step(d, past, &npast, future, &nfuture); }
int undo_again(Doc *d) { return swap_step(d, future, &nfuture, past, &npast); }

int undo_cancel(Doc *d)
{
    if (npast == 0)
        return 0;
    doc_free(d);
    *d = past[--npast].doc;
    mark_now = past[npast].mark;
    memset(&past[npast], 0, sizeof past[0]);
    return 1;
}

void undo_forget(void)
{
    if (npast > 0) {
        doc_free(&past[--npast].doc);
        mark_now = past[npast].mark;
    }
}

void undo_clear(void)
{
    drop_future();
    while (npast > 0)
        doc_free(&past[--npast].doc);
    mark_now = ++mark_last;
}

long undo_mark(void) { return mark_now; }
