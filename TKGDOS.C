/* TKGDOS.C - TKG on DOS: the screen (VESA true colour, or VGA's 256
 * colours), the keyboard (the BIOS), the mouse (its driver), the
 * character shapes (the video BIOS's own) and the clock.
 *
 * Part of TK, the DOSDev Toolkit. Free for any use: see LICENSE.
 * For DJGPP. The VESA part follows GFX.C, DOSDev's graphics layer.
 *
 * Two screens:
 *  big    640 x 480 in direct colour through VESA: 32, 24, 16 or 15
 *         bits a pixel, whichever the card has first. The picture is
 *         kept as 0x00RRGGBB and packed a row at a time into what the
 *         card wants.
 *  small  320 x 200, VGA mode 13h: 256 colours. The palette is set to
 *         a cube of 6 x 6 x 6 colours and 40 greys, and each pixel is
 *         shown as the nearest of them. A picture is a little off in
 *         colour on this screen; the big one shows it exactly.
 */
#include <dpmi.h>
#include <go32.h>
#include <pc.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/exceptn.h>
#include <sys/farptr.h>
#include <sys/movedata.h>
#include <time.h>
#include "TKG.H"

static int w, h, is_open, old_mode = 3;
static char why[240];

/* The big screen. */
static __dpmi_meminfo lfb;
static int selector, pitch, bytes;
static int r_size, r_at, g_size, g_at, b_size, b_at;

/* The character shapes, copied from the video BIOS when the screen
 * opens: 256 of 16 rows, 256 of 8. */
static unsigned char shapes16[256 * 16], shapes8[256 * 8];

/* ---- the video BIOS ------------------------------------------------------------- */

static unsigned word(const unsigned char *p) { return p[0] | p[1] << 8; }

static int video_mode(void)
{
    __dpmi_regs r;
    memset(&r, 0, sizeof r);
    r.h.ah = 0x0f;
    __dpmi_int(0x10, &r);
    return r.h.al;
}

static void set_mode(int mode)
{
    __dpmi_regs r;
    memset(&r, 0, sizeof r);
    r.x.ax = mode;
    __dpmi_int(0x10, &r);
}

/* INT 10h AX=1130h: where the BIOS keeps a set of character shapes.
 * BH=6 the 8 x 16 set, BH=3 the lower half of the 8 x 8 set, BH=4 its
 * upper half. The answer is a real-mode address, ES:BP. */
static void shapes_get(int which, unsigned char *out, int n)
{
    __dpmi_regs r;
    memset(&r, 0, sizeof r);
    r.x.ax = 0x1130;
    r.h.bh = (unsigned char)which;
    __dpmi_int(0x10, &r);
    dosmemget(r.x.es * 16UL + r.x.bp, n, out);
}

/* A VESA call that fills a block: the block is in DOS's memory (the
 * transfer buffer), since the BIOS can't reach the program's own. */
static unsigned vesa_ask(int ax, int cx, void *answer, size_t size)
{
    __dpmi_regs r;
    memset(&r, 0, sizeof r);
    r.x.ax = ax;
    r.x.cx = cx;
    r.x.es = __tb >> 4;
    r.x.di = __tb & 15;
    __dpmi_int(0x10, &r);
    dosmemget(__tb, size, answer);
    return r.x.ax;                      /* 004Fh: done */
}

/* Mode information (AX=4F01h), the parts used. Offset 0: attributes (bit
 * 0 usable, bit 4 graphics, bit 7 a linear frame buffer); 16: bytes a
 * row; 18, 20: width, height; 25: bits a pixel; 27: the memory model (6
 * is direct colour); 31 to 36: for red, green and blue, how many bits
 * and where they start; 40: the frame buffer's physical address. */
static int vesa_find(const unsigned short *modes, int n, unsigned char *m)
{
    static const int depths[4] = { 32, 24, 16, 15 };
    int d, i;
    for (d = 0; d < 4; d++)
        for (i = 0; i < n; i++)
            if (vesa_ask(0x4f01, modes[i], m, 256) == 0x004f && (word(m) & 0x91) == 0x91
                && word(m + 18) == 640 && word(m + 20) == 480 && m[27] == 6
                && (m[25] == depths[d] || (depths[d] == 15 && m[25] == 16 && m[33] == 5)))
                return modes[i];
    return -1;
}

static const char *big_open(void)
{
    unsigned char info[512], m[256];
    unsigned short modes[256];
    __dpmi_regs r;
    int n, mode;
    dosmemput("VBE2", 4, __tb);
    if (vesa_ask(0x4f00, 0, info, sizeof info) != 0x004f || memcmp(info, "VESA", 4))
        return "The video card has no VESA support, so no true colour.";
    /* The list of modes, copied first: it may be in the buffer the next
     * calls use. */
    dosmemget(word(info + 16) * 16UL + word(info + 14), sizeof modes, modes);
    for (n = 0; n < 256 && modes[n] != 0xffff; n++) {}
    if ((mode = vesa_find(modes, n, m)) < 0)
        return "The video card has no 640 x 480 mode in direct colour\nwith a linear frame buffer.";
    bytes = (m[25] + 7) / 8;
    pitch = word(m + 16);
    r_size = m[31]; r_at = m[32];
    g_size = m[33]; g_at = m[34];
    b_size = m[35]; b_at = m[36];
    /* The frame buffer is at a physical address, on the card. DPMI maps
     * it into the program's addresses, and a selector is made whose
     * segment starts there, so that offset 0 is the first pixel. */
    lfb.address = word(m + 40) | (unsigned long)word(m + 42) << 16;
    lfb.size = (unsigned long)pitch * 480;
    if (__dpmi_physical_address_mapping(&lfb)) {
        lfb.size = 0;
        return "DPMI couldn't map the video card's frame buffer.";
    }
    if ((selector = __dpmi_allocate_ldt_descriptors(1)) < 0
        || __dpmi_set_segment_base_address(selector, lfb.address)
        || __dpmi_set_segment_limit(selector, (lfb.size - 1) | 4095)) {
        selector = selector < 0 ? 0 : selector;
        return "DPMI couldn't give the program a selector for the frame buffer.";
    }
    memset(&r, 0, sizeof r);
    r.x.ax = 0x4f02;
    r.x.bx = mode | 0x4000;             /* bit 14: with its linear frame buffer */
    __dpmi_int(0x10, &r);
    if (r.x.ax != 0x004f) {
        snprintf(why, sizeof why, "The video card refused VESA mode %03Xh.", mode);
        return why;
    }
    return NULL;
}

/* The small screen's palette: entry r * 36 + g * 6 + b for the cube
 * (each of r, g, b from 0 to 5), then 40 greys from 216. The VGA's
 * palette takes 6 bits for each of red, green and blue (0 to 63),
 * through ports 3C8h (which entry) and 3C9h (three values). */
static void small_palette(void)
{
    int i;
    outportb(0x3c8, 0);
    for (i = 0; i < 216; i++) {
        outportb(0x3c9, (i / 36) * 63 / 5);
        outportb(0x3c9, (i / 6 % 6) * 63 / 5);
        outportb(0x3c9, (i % 6) * 63 / 5);
    }
    for (i = 0; i < 40; i++) {
        outportb(0x3c9, i * 63 / 39);
        outportb(0x3c9, i * 63 / 39);
        outportb(0x3c9, i * 63 / 39);
    }
}

/* ---- the mouse ------------------------------------------------------------------ */

static int has_mouse, has_wheel;

static int mouse_call(int ax, int *bx, int *cx, int *dx)
{
    __dpmi_regs r;
    memset(&r, 0, sizeof r);
    r.x.ax = ax;
    r.x.bx = bx ? *bx : 0;
    r.x.cx = cx ? *cx : 0;
    r.x.dx = dx ? *dx : 0;
    __dpmi_int(0x33, &r);
    if (bx) *bx = r.x.bx;
    if (cx) *cx = r.x.cx;
    if (dx) *dx = r.x.dx;
    return r.x.ax;
}

/* Function 0 asks whether a driver is there (FFFFh). The driver doesn't
 * know a VESA mode's size, so it is told how far the pointer may go
 * (functions 7 and 8). It never draws a pointer: TKG.C does. */
static void mouse_open(void)
{
    int bx = 0, cx, dx;
    /* INT 33h may point nowhere when no driver is loaded. */
    has_mouse = has_wheel = 0;
    if (_farpeekl(_dos_ds, 0x33 * 4) == 0 || (mouse_call(0, &bx, NULL, NULL) & 0xffff) != 0xffff)
        return;
    has_mouse = 1;
    cx = 0; dx = w == 640 ? 639 : 638;  /* mode 13h counts 640 across: two to a pixel */
    mouse_call(7, NULL, &cx, &dx);
    cx = 0; dx = h - 1;
    mouse_call(8, NULL, &cx, &dx);
    /* CuteMouse's wheel: function 11h answers 574Dh when the driver has
     * it, and CX bit 0 when the mouse has a wheel. */
    bx = cx = dx = 0;
    has_wheel = (mouse_call(0x11, &bx, &cx, &dx) & 0xffff) == 0x574d && (cx & 1);
}

/* Function 3 says where the pointer is and which buttons are down now.
 * A quick click can begin and end between two of TKG's looks, so the
 * driver is also asked how often each button went down since the last
 * time (function 5): a press that was missed is told as down for one
 * look, at the place it happened, and the look after tells the truth. */
int tkg_plat_mouse(int *x, int *y, int *buttons, int *wheel)
{
    static int told;                    /* the buttons, as last told */
    int bx = 0, cx = 0, dx = 0, b, i;
    *wheel = 0;
    if (!has_mouse)
        return 0;
    mouse_call(3, &bx, &cx, &dx);
    b = bx & 3;
    if (has_wheel)
        *wheel = (signed char)(bx >> 8);
    for (i = 0; i < 2; i++) {
        int n = i, px = 0, py = 0;
        mouse_call(5, &n, &px, &py);
        if (n > 0 && !(b & (1 << i)) && !(told & (1 << i))) {
            b |= 1 << i;                /* down and up again, unseen */
            cx = px;
            dx = py;
        }
    }
    told = b;
    *x = w == 640 ? cx : cx / 2;
    *y = dx;
    if (*x >= w) *x = w - 1;
    if (*y >= h) *y = h - 1;
    *buttons = b;
    return 1;
}

/* ---- opening and closing -------------------------------------------------------- */

static void on_crash(int sig)
{
    tkg_plat_close();
    signal(sig, SIG_DFL);
    raise(sig);                         /* now DJGPP says what happened, on a text screen */
}

const char *tkg_plat_open(int small, int *pw, int *ph)
{
    const char *e = NULL;
    if (is_open)
        tkg_plat_close();
    old_mode = video_mode();
    /* The shapes are read while the screen is still text. */
    shapes_get(6, shapes16, sizeof shapes16);
    shapes_get(3, shapes8, 128 * 8);
    shapes_get(4, shapes8 + 128 * 8, 128 * 8);
    if (small) {
        set_mode(0x13);
        if (video_mode() != 0x13)
            e = "This display has no VGA graphics.";
        else
            small_palette();
        w = 320;
        h = 200;
    } else {
        e = big_open();
        w = 640;
        h = 480;
    }
    if (e) {
        set_mode(old_mode);
        return e;
    }
    is_open = 1;
    *pw = w;
    *ph = h;
    mouse_open();
    /* Ctrl+C and Ctrl+Break must not end the program with the screen in
     * graphics: Ctrl+C comes as a key, and Break is ignored. */
    __djgpp_set_ctrl_c(0);
    signal(SIGINT, SIG_IGN);
    signal(SIGSEGV, on_crash);
    signal(SIGFPE, on_crash);
    signal(SIGILL, on_crash);
    signal(SIGABRT, on_crash);
    return NULL;
}

void tkg_plat_close(void)
{
    if (!is_open)
        return;
    is_open = 0;
    if (has_mouse)
        mouse_call(0, NULL, NULL, NULL);
    set_mode(old_mode == 0x13 || old_mode > 0x13 ? 3 : old_mode);
    if (selector)
        __dpmi_free_ldt_descriptor(selector);
    if (lfb.size)
        __dpmi_free_physical_address_mapping(&lfb);
    selector = 0;
    lfb.size = 0;
}

/* ---- showing -------------------------------------------------------------------- */

/* One colour, 0x00RRGGBB, as the card's bits: each part cut to the bits
 * the card has for it, and moved to where the card wants it. */
static unsigned pack(unsigned c)
{
    return ((c >> 16 & 255) >> (8 - r_size)) << r_at
         | ((c >> 8 & 255) >> (8 - g_size)) << g_at
         | ((c & 255) >> (8 - b_size)) << b_at;
}

void tkg_plat_show(const unsigned *pixels, int y0, int y1)
{
    static unsigned char line[640 * 4];
    int x, y;
    if (!is_open)
        return;
    for (y = y0; y < y1; y++) {
        const unsigned *row = pixels + y * w;
        if (w == 320) {
            for (x = 0; x < 320; x++) {
                unsigned c = row[x], r = c >> 16 & 255, g = c >> 8 & 255, b = c & 255;
                line[x] = (unsigned char)(r == g && g == b ? 216 + r * 39 / 255
                          : (r + 25) / 51 * 36 + (g + 25) / 51 * 6 + (b + 25) / 51);
            }
            dosmemput(line, 320, 0xa0000 + y * 320);
            continue;
        }
        if (bytes == 4 && r_at == 16 && g_at == 8 && b_at == 0) {
            movedata(_my_ds(), (unsigned)row, selector, (unsigned)(y * pitch), 640 * 4);
            continue;                   /* the card keeps pixels as we do: no packing */
        }
        for (x = 0; x < 640; x++) {
            unsigned v = pack(row[x]);
            int i;
            for (i = 0; i < bytes; i++)
                line[x * bytes + i] = (unsigned char)(v >> (8 * i));
        }
        movedata(_my_ds(), (unsigned)line, selector, (unsigned)(y * pitch), 640 * bytes);
    }
}

const unsigned char *tkg_plat_glyph(int c, int rows)
{
    return rows == 16 ? shapes16 + (c & 255) * 16 : shapes8 + (c & 255) * 8;
}

/* ---- the keyboard --------------------------------------------------------------- */

static int shift_flags(void)
{
    __dpmi_regs r;
    memset(&r, 0, sizeof r);
    r.h.ah = 0x12;
    __dpmi_int(0x16, &r);
    return r.h.al;                      /* bits 0, 1: Shift; 2: Ctrl; 3: Alt */
}

/* With Alt, the BIOS gives a letter's place on the keyboard (its scan
 * code), not the letter. */
static int alt_letter(int scan)
{
    static const char row1[] = "QWERTYUIOP", row2[] = "ASDFGHJKL", row3[] = "ZXCVBNM", digits[] = "1234567890";
    if (scan >= 0x10 && scan <= 0x19) return row1[scan - 0x10];
    if (scan >= 0x1E && scan <= 0x26) return row2[scan - 0x1E];
    if (scan >= 0x2C && scan <= 0x32) return row3[scan - 0x2C];
    if (scan >= 0x78 && scan <= 0x81) return digits[scan - 0x78];
    return 0;
}

/* A BIOS keystroke (scan code << 8 | character) as one of TK's keys:
 * the same table as TKDOS.C's, less the keys no TKG program has used. */
static int translate(int ax)
{
    int scan = (ax >> 8) & 0xFF, ch = ax & 0xFF, f = shift_flags();
    int shift = (f & 3) ? TK_SHIFT : 0;
    if (ch == 0 || (ch == 0xE0 && scan != 0)) {
        int a;
        switch (scan) {
        case 0x48: return TK_UP | shift;
        case 0x50: return TK_DOWN | shift;
        case 0x4B: return TK_LEFT | shift;
        case 0x4D: return TK_RIGHT | shift;
        case 0x47: return TK_HOME | shift;
        case 0x4F: return TK_END | shift;
        case 0x49: return TK_PGUP | shift;
        case 0x51: return TK_PGDN | shift;
        case 0x52: return TK_INS | shift;
        case 0x53: return TK_DEL | shift;
        case 0x8D: return TK_CTRL | TK_UP;
        case 0x91: return TK_CTRL | TK_DOWN;
        case 0x73: return TK_CTRL | TK_LEFT;
        case 0x74: return TK_CTRL | TK_RIGHT;
        case 0x0F: return TK_SHIFT | TK_TAB;
        case 0x85: return TK_F11;
        case 0x86: return TK_F12;
        }
        if (scan >= 0x3B && scan <= 0x44) return TK_F1 + scan - 0x3B;
        if (scan >= 0x54 && scan <= 0x5D) return TK_SHIFT | (TK_F1 + scan - 0x54);
        if (scan >= 0x5E && scan <= 0x67) return TK_CTRL | (TK_F1 + scan - 0x5E);
        if (scan >= 0x68 && scan <= 0x71) return TK_ALT | (TK_F1 + scan - 0x68);
        a = alt_letter(scan);
        return a ? TK_ALT | a : TK_NONE;
    }
    if (ch == 8 && scan == 0x0E) return TK_BACKSPACE;
    if (ch == 9 && scan == 0x0F) return TK_TAB;
    if (ch == 13) return TK_ENTER;
    if (ch == 27 && scan == 0x01) return TK_ESC;
    if (ch < 32) return TK_CTRL | ('@' + ch) | shift;   /* Ctrl+A is 1 */
    return ch;
}

int tkg_plat_key(void)
{
    __dpmi_regs r;
    for (;;) {
        memset(&r, 0, sizeof r);
        r.h.ah = 0x11;                  /* is a key waiting? (the zero flag says no) */
        __dpmi_int(0x16, &r);
        if (r.x.flags & 0x40)
            return TK_NONE;
        memset(&r, 0, sizeof r);
        r.h.ah = 0x10;                  /* take it */
        __dpmi_int(0x16, &r);
        if (translate(r.x.ax) != TK_NONE)
            return translate(r.x.ax);
    }
}

unsigned long tkg_plat_ms(void) { return (unsigned long)(uclock() * 1000 / UCLOCKS_PER_SEC); }
void tkg_plat_idle(void) { __dpmi_yield(); }
