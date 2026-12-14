/* TKGHOST.C - TKG's platform for tests on Linux: no screen and no
 * keyboard, but a picture in memory and a script of keys and mouse
 * moves. A test queues what the person would do, runs the program's
 * loop, and looks at what was drawn (or saves it as a picture to look
 * at: tkg_host_shot).
 *
 * Part of TK, the DOSDev Toolkit. Free for any use: see LICENSE.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "TKG.H"
#include "TKGHOST.H"

static unsigned screen[640 * 480];
static int w, h, shows;
static unsigned long clock_ms;

/* The script: keys, mouse states and pictures to save, in order. */
typedef struct { int kind, key, x, y, buttons, wheel; char name[64]; } Step;
enum { KEY, MOUSE, SHOT };
static Step steps[512];
static int nsteps, at;
static int mx, my, mb;

void tkg_host_reset(void) { nsteps = at = shows = 0; mx = my = mb = 0; }
int tkg_host_shows(void) { return shows; }
const unsigned *tkg_host_screen(void) { return screen; }
int tkg_host_left(void) { return nsteps - at; }

static Step *add(int kind)
{
    if (nsteps == 512) {
        fprintf(stderr, "TKGHOST: the script is over 512 steps\n");
        exit(3);
    }
    memset(&steps[nsteps], 0, sizeof steps[0]);
    steps[nsteps].kind = kind;
    return &steps[nsteps++];
}

void tkg_host_key(int k) { add(KEY)->key = k; }
void tkg_host_keys(const char *text) { for (; *text; text++) tkg_host_key((unsigned char)*text); }
void tkg_host_mouse(int x, int y, int buttons)
{
    Step *s = add(MOUSE);
    s->x = x; s->y = y; s->buttons = buttons;
}
void tkg_host_wheel(int steps_) { add(MOUSE)->wheel = steps_; steps[nsteps - 1].x = -1; }
void tkg_host_click(int x, int y)
{
    tkg_host_mouse(x, y, 1);
    tkg_host_mouse(x, y, 0);
}
void tkg_host_shot(const char *name) { snprintf(add(SHOT)->name, 64, "%s", name); }

/* The screen as a PPM picture (every picture viewer reads it). */
int tkg_host_save(const char *name)
{
    FILE *f = fopen(name, "wb");
    int i;
    if (!f)
        return -1;
    fprintf(f, "P6\n%d %d\n255\n", w, h);
    for (i = 0; i < w * h; i++) {
        fputc(screen[i] >> 16 & 255, f);
        fputc(screen[i] >> 8 & 255, f);
        fputc(screen[i] & 255, f);
    }
    return fclose(f);
}

const char *tkg_plat_open(int small, int *pw, int *ph)
{
    if (!small && getenv("TKG_HOST_SMALL_ONLY"))
        return "This display has no true colour.";
    *pw = w = small ? 320 : 640;
    *ph = h = small ? 200 : 480;
    return NULL;
}
void tkg_plat_close(void) {}

void tkg_plat_show(const unsigned *pixels, int y0, int y1)
{
    memcpy(screen + y0 * w, pixels + y0 * w, (size_t)(y1 - y0) * w * sizeof *pixels);
    shows++;
}

/* Pictures asked for are saved when their turn comes, which is when the
 * program next asks for a key: after it has drawn. */
static void shots(void)
{
    while (at < nsteps && steps[at].kind == SHOT)
        tkg_host_save(steps[at++].name);
}

int tkg_plat_key(void)
{
    shots();
    if (at < nsteps && steps[at].kind == KEY)
        return steps[at++].key;
    return TK_NONE;
}

int tkg_plat_mouse(int *x, int *y, int *buttons, int *wheel)
{
    *wheel = 0;
    shots();
    if (at < nsteps && steps[at].kind == MOUSE) {
        if (steps[at].x >= 0) {
            mx = steps[at].x;
            my = steps[at].y;
            mb = steps[at].buttons;
        }
        *wheel = steps[at].wheel;
        at++;
    }
    *x = mx; *y = my; *buttons = mb;
    return 1;
}

/* Each look at the clock moves it on, so time passes in a test, the
 * same amount every run. */
unsigned long tkg_plat_ms(void) { return clock_ms += 10; }
void tkg_host_wait(unsigned long ms) { clock_ms += ms; }

/* A program waiting for a key that the script hasn't got would wait for
 * ever: the test is wrong, and says so. */
void tkg_plat_idle(void)
{
    shots();
    if (at >= nsteps) {
        fprintf(stderr, "TKGHOST: the program wants a key and the script has ended\n");
        tkg_host_save("stuck.ppm");
        exit(3);
    }
}

/* Characters 32 to 126, 5 dots wide and 8 high, one number each: row r
 * is bits 5r to 5r+4, the leftmost dot the highest bit. (GFX.C's font.) */
static const unsigned long long font[95] = {
    0x0000000000, 0x0100421084, 0x000000014a, 0x0295f57d4a, 0x013c5751e4, 0x00e6820b38,
    0x036554524c, 0x0000000084, 0x0088842082, 0x0208210888, 0x0009575480, 0x00084f9080,
    0x4108000000, 0x00000f8000, 0x0100000000, 0x0020820820, 0x03a39ace2e, 0x0388421184,
    0x07d041062e, 0x03a211105f, 0x0085f928c2, 0x03a210fa1f, 0x03a31f4106, 0x021082083f,
    0x03a317462e, 0x030417c62e, 0x0008001000, 0x4108001000, 0x0088882082, 0x0001f07c00,
    0x0208208888, 0x010041062e, 0x03ab56862e, 0x04631fc62e, 0x07a31f463e, 0x03a308422e,
    0x072518c65c, 0x07e10f421f, 0x04210f421f, 0x03e31bc22e, 0x04631fc631, 0x038842108e,
    0x0324210847, 0x04654c5251, 0x07e1084210, 0x04631ad771, 0x04633ae631, 0x03a318c62e,
    0x04210f463e, 0x036558c62e, 0x04654f463e, 0x078217420f, 0x010842109f, 0x03a318c631,
    0x011518c631, 0x02ab5ac631, 0x0462a22a31, 0x0108454631, 0x07e082083f, 0x039084210e,
    0x0002222200, 0x038421084e, 0x0000004544, 0xf800000000, 0x0000000088, 0x03e2f0b800,
    0x07a31cda10, 0x03a3083800, 0x03e319b421, 0x03a1f8b800, 0x02108e2126, 0x705f18bc00,
    0x04631cda10, 0x0388423004, 0x6484211802, 0x04a98a4a10, 0x038842108c, 0x04635ae800,
    0x04631cd800, 0x03a318b800, 0x843d18f800, 0x085f18bc00, 0x04210cd800, 0x0782e83c00,
    0x0192847108, 0x036718c400, 0x011518c400, 0x02ab58c400, 0x0454454400, 0x705f18c400,
    0x07d0417c00, 0x0088441082, 0x0108421084, 0x0208411088, 0x00002aa000
};

/* The test font: the 5 x 8 one, each row twice for 16 rows. Other
 * characters are a small box. */
const unsigned char *tkg_plat_glyph(int c, int rows)
{
    static unsigned char dots[16];
    int r, col;
    for (r = 0; r < rows; r++) {
        int fr = rows == 16 ? r / 2 : r;
        unsigned char bits = 0;
        if (c == 0xFB)                                  /* the tick */
            bits = (unsigned char)(fr >= 2 && fr <= 6 ? 0x04 << (fr - 2 < 3 ? 6 - fr : fr - 4) : 0);
        else if (c < 32 || c > 126)
            bits = (unsigned char)(fr > 1 && fr < 7 ? (fr == 2 || fr == 6 ? 0x7C : 0x44) : 0);
        else
            for (col = 0; col < 5; col++)
                if (font[c - 32] >> (fr * 5 + 4 - col) & 1)
                    bits |= (unsigned char)(0x40 >> col);
        dots[r] = bits;
    }
    return dots;
}
