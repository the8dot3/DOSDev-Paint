/* Altered for DOSDev Paint: function keys and Alt-X. */
/* GFX.C - the graphics layer GFX.H describes.
 * Part of DOSDev's graphics layer. zlib licence: see LICENSE.TXT in this
 * project. Free for any use: read it, change it, give it away or sell it.
 *
 * Three parts: (1) what both back ends share; (2) the back end, SDL3 when
 * GFX_SDL3 is defined, else the PC's own hardware, each as the same six
 * small functions (open the mode, show a frame, set a palette entry, read
 * the keys, read the clock, close the mode); (3) the functions GFX.H
 * promises, written once on top of those six, with the 8x8 font, the
 * text and the frame-time readout.
 */
#define SDL_MAIN_NOIMPL     /* SDL3's main() goes in MAIN.C, through GFX.H */
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "GFX.H"

/* ---- 1. Shared by both back ends ---------------------------------------- */

unsigned char *gfx_pixels8;
unsigned int  *gfx_pixels32;
int gfx_width, gfx_height;
static int depth;                     /* 8 or 32 while open, 0 when closed */
static unsigned char palette[256][3]; /* depth 8: the colour of each index */

/* Keys held, and keys pressed but not read yet (a ring of 32; head ==
 * tail is empty). The back end calls key_event for each key going down
 * or up: the hardware from the keyboard interrupt, SDL3 from its events. */
static volatile unsigned char held[GFX_KEYS];
static volatile int queue[32], head, tail;

static void key_event(int key, int down)
{
    if (key <= 0 || key >= GFX_KEYS)
        return;
    if (down && !held[key] && (tail + 1) % 32 != head) {
        queue[tail] = key;
        tail = (tail + 1) % 32;
    }
    held[key] = (unsigned char)down;
}

/* ---- 2. The back end ---------------------------------------------------- */

#if defined(GFX_SDL3)
/* SDL3: a window, a texture the frame buffer is copied into each frame,
 * and SDL's events and clock. SDL does by itself what the other half does
 * by hand (on DOS, it sets a VESA mode). It builds for Linux SDL3 too. */
#include <SDL3/SDL.h>

static SDL_Window *window;
static SDL_Renderer *renderer;
static SDL_Texture *texture;   /* the picture, 0x00RRGGBB a pixel, as SDL holds it */
static Uint32 colours[256];    /* depth 8: each palette entry, as 0x00RRGGBB */
static Uint32 *rgb;            /* depth 8: the frame, put through the palette */
static char why[200];          /* what mode_open says when it fails */
static void mode_close(void);

static const char *sdl_failed(const char *what)
{
    snprintf(why, sizeof why, "SDL3 couldn't %s: %s", what, SDL_GetError());
    mode_close();
    return why;
}

static const char *mode_open(int width, int height, int bits)
{
    if (!SDL_Init(SDL_INIT_VIDEO))
        return sdl_failed("start its video (SDL_Init)");
    if (!SDL_CreateWindowAndRenderer("GFX", width, height, SDL_WINDOW_RESIZABLE, &window, &renderer))
        return sdl_failed("open a window (SDL_CreateWindowAndRenderer)");
    /* Show frames at the screen's refresh (the other half waits for the
     * retrace), and in a bigger window, scaled by a whole number, sharp. */
    SDL_SetRenderVSync(renderer, 1);
    SDL_HideCursor();   /* the mouse's pointer would sit on the picture */
    SDL_SetRenderLogicalPresentation(renderer, width, height, SDL_LOGICAL_PRESENTATION_INTEGER_SCALE);
    texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_STREAMING, width, height);
    if (!texture)
        return sdl_failed("make the picture's texture (SDL_CreateTexture)");
    SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_NEAREST);
    if (bits == 8 && !(rgb = malloc((size_t)width * height * 4))) {
        mode_close();
        return "There isn't enough memory\nfor the frame buffer.";
    }
    return 0;
}

/* SDL3 has no 256-colour screen to give us, so at depth 8 each pixel's
 * palette index is looked up here, and the texture gets true colour. */
static void frame_show(void)
{
    const void *pixels = gfx_pixels32;
    int i;
    if (gfx_pixels8) {
        for (i = 0; i < gfx_width * gfx_height; i++)
            rgb[i] = colours[gfx_pixels8[i]];
        pixels = rgb;
    }
    SDL_UpdateTexture(texture, NULL, pixels, gfx_width * 4);
    SDL_RenderClear(renderer);
    SDL_RenderTexture(renderer, texture, NULL, NULL);
    SDL_RenderPresent(renderer);
}

static void palette_set(int index, int r, int g, int b)
{
    colours[index] = (Uint32)r << 16 | (Uint32)g << 8 | (Uint32)b;
}

/* SDL's key codes are its own; letters are lower case ('a'), the arrows
 * large numbers. They are made into GFX.H's here. Closing the window is
 * taken as Esc. */
static void keys_read(void)
{
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        if (e.type == SDL_EVENT_QUIT) {
            key_event(GFX_ESC, 1);
        } else if (e.type == SDL_EVENT_KEY_DOWN || e.type == SDL_EVENT_KEY_UP) {
            SDL_Keycode k = e.key.key;   /* read only from a key event */
            int key = k == SDLK_LEFT ? GFX_LEFT : k == SDLK_RIGHT ? GFX_RIGHT : k == SDLK_UP ? GFX_UP
                    : k == SDLK_DOWN ? GFX_DOWN : k >= 'a' && k <= 'z' ? (int)k - 32 : k < 128 ? (int)k : 0;
            if (k==SDLK_F1) key=GFX_F1;
            if (k==SDLK_F2) key=GFX_F2;
            if (k==SDLK_F10) key=GFX_F10;
            if (k=='x' && (e.key.mod & SDL_KMOD_ALT)) key=GFX_EXIT;
            key_event(key, e.type == SDL_EVENT_KEY_DOWN);
        }
    }
}

static unsigned long clock_ms(void) { return (unsigned long)SDL_GetTicks(); }

static void mode_close(void)   /* SDL's Destroy functions take 0 too */
{
    free(rgb);
    SDL_DestroyTexture(texture);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    rgb = 0; texture = 0; renderer = 0; window = 0;
    SDL_Quit();
}

#else
/* The PC's own hardware, through DJGPP. A DJGPP program runs in 32-bit
 * protected mode under a DPMI host (CWSDPMI, which DOSDev has, or Windows's).
 * It can't call the BIOS as a real-mode DOS program does, so it asks DPMI
 * to (__dpmi_int), and it reaches memory outside itself through DPMI too.
 *   The picture: VGA mode 13h (320x200, a byte a pixel: a palette index,
 *     at address A0000h) or a VESA mode (true colour, 4 or 3 bytes a
 *     pixel, in a "linear frame buffer" on the video card), set by INT 10h.
 *   The palette: the VGA's colour registers, at ports 3C8h and 3C9h.
 *   The keys: the keyboard's interrupt, INT 9, at every key down or up.
 *   The time: uclock(), which counts the PC's timer chip, 1193180 a second. */
#include <dpmi.h>
#include <go32.h>
#include <pc.h>
#include <stdint.h>
#include <sys/nearptr.h>
#include <time.h>

static char why[200];          /* what mode_open says when it fails */
static int old_mode = -1;      /* the mode before (text: 3), once we change it */
static int near_ok;            /* 1: DJGPP lets a plain pointer reach any memory */
static int bytes;              /* bytes a pixel on the screen: 1, 3 or 4 */
static unsigned pitch;         /* bytes from the start of a row to the next's */
static unsigned long screen;   /* the screen's linear address */
static __dpmi_meminfo lfb;     /* VESA: the linear frame buffer, as DPMI mapped it */
static int selector;           /* VESA, no near pointer: a selector for it */
static int scale = 1, top;     /* 320x200 shown in 640x480: 2, from row 40 */
static unsigned char row[640 * 4];   /* a row as the screen has it */
static void mode_close(void);

/* Put n bytes at offset bytes into the screen, the fastest way DJGPP has.
 * Near pointer: the program's own segment covers all memory, so the screen
 * is a plain pointer (its base is read each time: it can move). Else mode
 * 13h's memory, below 1 MB, by dosmemput; or the linear frame buffer by a
 * selector of its own, with movedata. */
static void screen_put(unsigned offset, const void *from, size_t n)
{
    if (near_ok)
        memcpy((unsigned char *)(screen + __djgpp_conventional_base) + offset, from, n);
    else if (!selector)
        dosmemput(from, n, screen + offset);
    else
        movedata(_my_ds(), (unsigned)(uintptr_t)from, selector, offset, n);
}

static int video_mode(void)     /* INT 10h AH=0Fh: which mode is the screen in? */
{
    __dpmi_regs r = { .h.ah = 0x0f };
    __dpmi_int(0x10, &r);
    return r.h.al;
}

static const char *vga_open(void)
{
    __dpmi_regs r = { .x.ax = 0x0013 };   /* INT 10h AH=00h: set mode AL */
    int now;
    old_mode = video_mode();
    __dpmi_int(0x10, &r);
    if ((now = video_mode()) != 0x13) {
        snprintf(why, sizeof why, "The video BIOS didn't set mode 13h:\n"
                 "after INT 10h AX=0013h (VGA, 320x200) it reports mode %02Xh.", now);
        return why;
    }
    bytes = 1;
    pitch = 320;
    screen = 0xa0000;
    return 0;
}

/* The video BIOS's answers come in a block of memory below 1 MB, where
 * real-mode code can write: DJGPP's transfer buffer, __tb. ES:DI points
 * the BIOS at it; dosmemget copies it out. Numbers in it are little-endian. */
static unsigned word(const unsigned char *p) { return p[0] | p[1] << 8; }

static unsigned vesa_ask(int ax, int cx, void *answer, size_t size)
{
    __dpmi_regs r = { .x.ax = ax, .x.cx = cx, .x.es = __tb >> 4, .x.di = __tb & 15 };
    __dpmi_int(0x10, &r);
    dosmemget(__tb, size, answer);
    return r.x.ax;   /* 004Fh: done */
}

/* AX=4F01h: about mode CX. Offset 0: attributes (bit 0 the screen can
 * show it, bit 4 graphics, bit 7 a linear frame buffer); 16: bytes a row;
 * 18, 20: width, height; 25: bits a pixel; 27: the memory model (6: direct
 * colour); 32: the bit red starts at; 40: the frame buffer's physical
 * address; 50 (VBE 3): bytes a row in the linear frame buffer. Red at bit
 * 16 means 32 bits a pixel is 0x00RRGGBB, and 24 is B, G, R. The first of
 * the n modes listed that is width x height at 32 bits, else 24; or -1. */
static int vesa_find(const unsigned short *modes, int n, int width, int height)
{
    unsigned char m[256];
    int i, want;
    for (want = 32; want >= 24; want -= 8)
        for (i = 0; i < n; i++)
            if (vesa_ask(0x4f01, modes[i], m, sizeof m) == 0x004f && (word(m) & 0x91) == 0x91
                && (int)word(m + 18) == width && (int)word(m + 20) == height && m[25] == want
                && m[27] == 6 && m[32] == 16)
                return modes[i];
    return -1;
}

static const char *vesa_open(int width, int height)
{
    unsigned char info[512], m[256];
    unsigned short modes[256];
    __dpmi_regs r;
    unsigned ax;
    int n, mode, version;
    /* AX=4F00h: is there VESA, and which modes has it? "VBE2" asks for the
     * version 2 answer: the signature "VESA", the version, and at offset
     * 14 a far pointer to the list of mode numbers, ending in FFFFh. */
    dosmemput("VBE2", 4, __tb);
    if ((ax = vesa_ask(0x4f00, 0, info, sizeof info)) != 0x004f || memcmp(info, "VESA", 4)) {
        snprintf(why, sizeof why, "The video BIOS has no VESA support,\n"
                 "so no true colour: INT 10h AX=4F00h answered AX=%04Xh.", ax);
        return why;
    }
    version = word(info + 4);
    /* Copy the list first: it may be inside the buffer the next calls use. */
    dosmemget(word(info + 16) * 16UL + word(info + 14), sizeof modes, modes);
    for (n = 0; n < 256 && modes[n] != 0xffff; n++) {}
    /* Many video BIOSes have no 320x200 in true colour. Then 640x480, each
     * pixel shown as 2x2, the 400 rows in the middle of the 480. */
    scale = 1;
    top = 0;
    mode = vesa_find(modes, n, width, height);
    if (mode < 0 && width == 320 && (mode = vesa_find(modes, n, 640, 480)) >= 0) {
        scale = 2;
        top = 40;
    }
    if (mode < 0) {
        snprintf(why, sizeof why, "No true-colour mode was found:\n"
                 "the video BIOS (VESA %d.%d) lists %d modes, and none is\n"
                 "%s at 32 or 24 bits a pixel with a linear frame buffer.", version >> 8,
                 version & 255, n, width == 320 ? "320x200 or 640x480" : "640x480");
        return why;
    }
    vesa_ask(0x4f01, mode, m, sizeof m);
    bytes = m[25] / 8;
    pitch = version >= 0x300 && word(m + 50) ? word(m + 50) : word(m + 16);
    /* The frame buffer is at a physical address (on the video card); DPMI
     * maps it to a linear address the program can use. */
    lfb.address = word(m + 40) | (unsigned long)word(m + 42) << 16;
    lfb.size = pitch * word(m + 20);
    if (__dpmi_physical_address_mapping(&lfb)) {
        snprintf(why, sizeof why, "DPMI couldn't map the frame buffer\n"
                 "of VESA mode %03Xh (%lu bytes at physical address %08lXh).",
                 mode, lfb.size, lfb.address);
        lfb.size = 0;
        return why;
    }
    screen = lfb.address;
    /* Without a near pointer: a selector whose segment starts at the frame
     * buffer. A limit over 1 MB must end on a 4 KB page. */
    if (!near_ok && ((selector = __dpmi_allocate_ldt_descriptors(1)) < 0
                     || __dpmi_set_segment_base_address(selector, screen)
                     || __dpmi_set_segment_limit(selector, (lfb.size - 1) | 4095))) {
        selector = selector < 0 ? 0 : selector;
        return "DPMI couldn't give the program\na selector for the VESA frame buffer.";
    }
    /* AX=4F02h: set mode BX; bit 14 asks for its linear frame buffer. */
    old_mode = video_mode();
    r = (__dpmi_regs){ .x.ax = 0x4f02, .x.bx = mode | 0x4000 };
    __dpmi_int(0x10, &r);
    if (r.x.ax != 0x004f) {
        snprintf(why, sizeof why, "The video BIOS refused VESA mode\n"
                 "%03Xh (%dx%d, %d bits a pixel, linear frame buffer):\n"
                 "INT 10h AX=4F02h answered AX=%04Xh.", mode, word(m + 18),
                 word(m + 20), bytes * 8, r.x.ax);
        return why;
    }
    return 0;
}

/* The keyboard interrupt. At each key down or up the keyboard puts a scan
 * code at port 60h (the key's number, plus 80h when it goes up; the arrows
 * and some others come after an E0h) and interrupts the program, between
 * any two of its instructions. The handler keeps the code for keys_read,
 * no more. It is chained: the old handler runs after it (DJGPP's, which
 * notices Ctrl+C, then the BIOS's, which tells the interrupt controller
 * the interrupt is done: EOI, 20h to port 20h), so it sends no EOI itself.
 * DPMI may have paged the program out to disk when the interrupt comes:
 * so the handler's code and data are locked in memory. */
static volatile unsigned char scans[64];
static volatile unsigned scans_in;   /* scan codes kept, ever */
static unsigned scans_out;           /* ...and taken by keys_read */
static _go32_dpmi_seginfo old_keyboard, new_keyboard;
static int keyboard_on, alt_down;

/* The port is read by an IN instruction written here, not by inportb():
 * without optimisation (-O0, for debugging) inportb is a call into the C
 * library, code that isn't locked, and the handler must call nothing. */
static void keyboard_interrupt(void)
{
    unsigned char code;
    __asm__ __volatile__("inb $0x60, %%al" : "=a"(code));
    scans[scans_in % 64] = code;
    scans_in++;
}
static void keyboard_interrupt_end(void) {}   /* marks where its code ends */

/* Scan codes 0 to 57 (US layout) as GFX.H's keys; 0: a key it has no name for. */
static const char keymap[] = "\0\033" "1234567890-=\b\t" "QWERTYUIOP[]\r\0"
                             "ASDFGHJKL;'`\0\\" "ZXCVBNM,./\0*\0 ";

static const char *keyboard_open(void)
{
    _go32_dpmi_lock_code((void *)keyboard_interrupt,
                         (char *)keyboard_interrupt_end - (char *)keyboard_interrupt);
    _go32_dpmi_lock_data((void *)scans, sizeof scans);
    _go32_dpmi_lock_data((void *)&scans_in, sizeof scans_in);
    alt_down = 0;
    scans_out = scans_in;
    _go32_dpmi_get_protected_mode_interrupt_vector(9, &old_keyboard);
    new_keyboard.pm_offset = (unsigned long)keyboard_interrupt;
    new_keyboard.pm_selector = _go32_my_cs();
    /* (DJGPP allocates a small wrapper for the chain, and has no way to free it.) */
    if (_go32_dpmi_chain_protected_mode_interrupt_vector(9, &new_keyboard))
        return "DPMI couldn't hook the keyboard\ninterrupt (INT 9).";
    keyboard_on = 1;
    return 0;
}

static const char *mode_open(int width, int height, int bits)
{
    const char *failed;
    near_ok = __djgpp_nearptr_enable();
    failed = bits == 8 ? vga_open() : vesa_open(width, height);
    if (!failed)
        failed = keyboard_open();
    if (failed)
        mode_close();
    return failed;
}

/* Wait for the vertical retrace (bit 3 of port 3DAh is 1 while the beam
 * goes back to the top), then copy from the top down. The copy outlasts the
 * retrace, but it starts at the top with the beam, and while it stays ahead
 * no frame shows two pictures. Some VESA modes never set bit 3: wait 20 ms at most. */
static void frame_show(void)
{
    uclock_t give_up = uclock() + UCLOCKS_PER_SEC / 50;
    int x, y, i;
    while ((inportb(0x3da) & 8) && uclock() < give_up)    /* in one: let it end */
        ;
    while (!(inportb(0x3da) & 8) && uclock() < give_up)   /* then wait for the next */
        ;
    if (bytes == 1) {
        screen_put(0, gfx_pixels8, 320 * 200);
        return;
    }
    for (y = 0; y < gfx_height; y++) {
        const unsigned int *p = gfx_pixels32 + y * gfx_width;
        unsigned char *q = row;
        if (bytes == 4 && scale == 1) {   /* the frame's row is the screen's */
            screen_put(y * pitch, p, gfx_width * 4);
            continue;
        }
        for (x = 0; x < gfx_width; x++)   /* each pixel, scale times */
            for (i = 0; i < scale; i++, q += bytes) {
                q[0] = (unsigned char)p[x];           /* blue */
                q[1] = (unsigned char)(p[x] >> 8);    /* green */
                q[2] = (unsigned char)(p[x] >> 16);   /* red */
                if (bytes == 4)
                    q[3] = 0;
            }
        for (i = 0; i < scale; i++)       /* and the row, scale times */
            screen_put((top + y * scale + i) * pitch, row, q - row);
    }
}

/* The VGA's colour registers: write the entry's number to port 3C8h, then
 * its red, green and blue to port 3C9h, each 0 to 63 (6 bits). */
static void palette_set(int index, int r, int g, int b)
{
    if (bytes != 1)
        return;
    outportb(0x3c8, (unsigned char)index);
    outportb(0x3c9, (unsigned char)(r >> 2));
    outportb(0x3c9, (unsigned char)(g >> 2));
    outportb(0x3c9, (unsigned char)(b >> 2));
}

/* The scan codes the interrupt kept, as keys going down and up. The BIOS
 * saw the keys too, so its buffer is emptied: else they would be typed at
 * the DOS prompt when the program ends. */
static void keys_read(void)
{
    static int extended;   /* the last code was E0h */
    int code, key, down;
    while (kbhit())
        getkey();
    if (scans_in - scans_out > 64)   /* more than the ring holds: the newest 64 */
        scans_out = scans_in - 64;
    while (scans_out != scans_in) {
        code = scans[scans_out++ % 64];
        if (code == 0xe0) {
            extended = 1;
            continue;
        }
        down = !(code & 0x80);
        code &= 0x7f;
        /* The arrows (the keypad's too). After E0h, only Enter (the
         * keypad's) is named: E0h tells apart keys GFX.H has no name for. */
        key = code == 0x48 ? GFX_UP : code == 0x50 ? GFX_DOWN : code == 0x4b ? GFX_LEFT
            : code == 0x4d ? GFX_RIGHT : extended && code != 0x1c ? 0
            : code < (int)sizeof keymap - 1 ? keymap[code] : 0;
        if (code==0x38) alt_down=down;
        if (code==0x3b) key=GFX_F1;
        if (code==0x3c) key=GFX_F2;
        if (code==0x44) key=GFX_F10;
        if (key=='X' && (alt_down || (!down && held[GFX_EXIT]))) key=GFX_EXIT;
        key_event(key, down);
        extended = 0;
    }
}

static unsigned long clock_ms(void) { return (unsigned long)(uclock() * 1000 / UCLOCKS_PER_SEC); }

/* Undo what mode_open did, in the reverse order, as far as it got. */
static void mode_close(void)
{
    __dpmi_regs r = { .x.ax = (unsigned short)old_mode };   /* AH=00h: set mode AL */
    if (keyboard_on) _go32_dpmi_set_protected_mode_interrupt_vector(9, &old_keyboard);
    if (old_mode >= 0) __dpmi_int(0x10, &r);
    if (selector)      __dpmi_free_ldt_descriptor(selector);
    if (lfb.size)      __dpmi_free_physical_address_mapping(&lfb);
    if (near_ok)       __djgpp_nearptr_disable();   /* a program that uses them too: enable again */
    keyboard_on = selector = near_ok = 0;
    old_mode = -1;
    lfb.size = 0;
    while (kbhit())    /* keys the BIOS still has: not for the DOS prompt */
        getkey();
}

#endif /* GFX_SDL3 */

/* ---- 3. What GFX.H promises --------------------------------------------- */

static const char *error_text = "";
static unsigned long start_ms;

const char *gfx_error(void) { return error_text; }
unsigned long gfx_ms(void) { return clock_ms() - start_ms; }
int gfx_key(int key) { return key > 0 && key < GFX_KEYS && held[key]; }

int gfx_pressed(void)
{
    int key = 0;
    if (head == tail) keys_read();
    if (head != tail) {
        key = queue[head];
        head = (head + 1) % 32;
    }
    return key;
}

/* The layer keeps its own copy of the palette (the readout picks its
 * colours from it), then tells the back end. Only while the screen is
 * open at depth 8: after gfx_close, the VGA's colours are left alone. */
void gfx_palette(int index, int r, int g, int b)
{
    if (depth != 8 || index < 0 || index > 255)
        return;
    palette[index][0] = (unsigned char)r;
    palette[index][1] = (unsigned char)g;
    palette[index][2] = (unsigned char)b;
    palette_set(index, r, g, b);
}

/* The font: characters 32 to 126, 5 dots wide and 8 high, one number
 * each. Row r is bits 5r to 5r+4, the leftmost dot the highest bit. */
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

/* Each character is a 5x8 block of dots: bit (row * 5 + 4 - col) of its
 * number says whether the dot at row, col is drawn. */
void gfx_text(int x, int y, const char *text, unsigned colour)
{
    int row, col, px, py;
    for (; *text; text++, x += 8) {
        unsigned char c = (unsigned char)*text;
        for (row = 0; row < 8; row++)
            for (col = 0; col < 5; col++) {
                px = x + 1 + col;
                py = y + row;
                if (c < 32 || c > 126 || !(font[c - 32] >> (row * 5 + 4 - col) & 1)
                    || px < 0 || py < 0 || px >= gfx_width || py >= gfx_height)
                    continue;
                if (gfx_pixels8)
                    gfx_pixels8[py * gfx_width + px] = (unsigned char)colour;
                else
                    gfx_pixels32[py * gfx_width + px] = colour;
            }
    }
}

/* The frame-time readout: gfx_show times each frame, and once a second
 * works the line out again. It is drawn into the top left of the frame
 * buffer (at depth 8 in the palette's lightest entry on its darkest),
 * shown, and what was under it put back, so the program finds its frame
 * as it left it. */
static int readout_on;
static char readout[96] = "measuring";
static unsigned long last_ms, second_ms, total_ms, worst_ms, frames;
static unsigned char under[10 * 320 * 4];   /* the leftmost 320 pixels of its 10 rows */

void gfx_frame_time(int on) { readout_on = on; }

static void readout_measure(void)
{
    unsigned long now = gfx_ms(), took = now - last_ms;
    last_ms = now;
    if (frames++ > 0) {
        total_ms += took;
        worst_ms = took > worst_ms ? took : worst_ms;
    }
    if (now - second_ms >= 1000 && frames > 1) {
        snprintf(readout, sizeof readout, "%lu ms a frame, worst %lu, %lu fps",
                 total_ms / (frames - 1), worst_ms, (frames - 1) * 1000 / (now - second_ms));
        readout[38] = 0;                    /* at most 38 characters: 308 pixels */
        second_ms = now;
        total_ms = worst_ms = 0;
        frames = 1;
    }
}

static void readout_show(void)
{
    int size = depth / 8, row = 320 * size, y, i, sum, light = -1, dark = 766;
    unsigned ink = 0xffffff, paper = 0;
    for (i = 0; depth == 8 && i < 256; i++) {
        sum = palette[i][0] + palette[i][1] + palette[i][2];
        if (sum > light) { light = sum; ink = i; }
        if (sum < dark) { dark = sum; paper = i; }
    }
    unsigned char *fb = gfx_pixels8 ? gfx_pixels8 : (unsigned char *)gfx_pixels32;
    for (y = 0; y < 10; y++) {
        memcpy(under + y * row, fb + y * gfx_width * size, row);
        if (depth == 8)
            memset(fb + y * gfx_width, paper, strlen(readout) * 8 + 4);
        else
            memset(fb + y * gfx_width * 4, 0, (strlen(readout) * 8 + 4) * 4);
    }
    gfx_text(2, 1, readout, ink);
    frame_show();
    for (y = 0; y < 10; y++)
        memcpy(fb + y * gfx_width * size, under + y * row, row);
}

/* A program can end without calling gfx_close: it returns from main or
 * calls exit(), Ctrl+C stops it (SIGINT), or it crashes (SIGSEGV, SIGFPE,
 * SIGABRT). The screen would stay in graphics, and on the hardware the
 * keyboard interrupt would still lead into a program that's gone: the
 * next key would hang the PC. So while the screen is open, gfx_close runs
 * at exit and on those signals. Then Ctrl+C ends the program quietly, with
 * exit status 130 (128 + SIGINT, as shells report it); a crash goes on as
 * a crash does (in DJGPP: its registers and the functions it was in). */
static const int signals[4] = { SIGINT, SIGSEGV, SIGFPE, SIGABRT };
static void (*old_handlers[4])(int);
static int at_exit;

static void on_signal(int sig)
{
    gfx_close();
    if (sig == SIGINT)
        exit(130);
    signal(sig, SIG_DFL);
    raise(sig);
}

int gfx_open(int width, int height, int bits)
{
    int i;
    gfx_close();
    if (!(width == 320 && height == 200 && (bits == 8 || bits == 32))
        && !(width == 640 && height == 480 && bits == 32)) {
        error_text = "The screen can be 320x200 at depth 8\nor 32, or 640x480 at depth 32.";
        return 0;
    }
    if (bits == 8)
        gfx_pixels8 = calloc((size_t)width * height, 1);
    else
        gfx_pixels32 = calloc((size_t)width * height, 4);
    if (!gfx_pixels8 && !gfx_pixels32) {
        error_text = "There isn't enough memory\nfor the frame buffer.";
        return 0;
    }
    gfx_width = width;
    gfx_height = height;
    memset((void *)held, 0, sizeof held);
    head = tail = 0;
    error_text = mode_open(width, height, bits);
    if (error_text) {
        free(gfx_pixels8); free(gfx_pixels32);
        gfx_pixels8 = 0; gfx_pixels32 = 0;
        gfx_width = gfx_height = 0;
        return 0;
    }
    error_text = "";
    depth = bits;
    for (i = 0; bits == 8 && i < 256; i++)
        gfx_palette(i, i, i, i);
    start_ms = clock_ms();
    last_ms = second_ms = total_ms = worst_ms = frames = 0;
    strcpy(readout, "measuring");
    if (!at_exit)
        at_exit = atexit(gfx_close) == 0;
    for (i = 0; i < 4; i++)
        old_handlers[i] = signal(signals[i], on_signal);
    return 1;
}

void gfx_close(void)
{
    int i;
    if (!depth)
        return;
    depth = 0;
    for (i = 0; i < 4; i++)
        signal(signals[i], old_handlers[i]);
    mode_close();
    free(gfx_pixels8); free(gfx_pixels32);
    gfx_pixels8 = 0; gfx_pixels32 = 0;
    gfx_width = gfx_height = 0;
}

void gfx_show(void)
{
    if (!depth)
        return;
    readout_measure();
    if (readout_on)
        readout_show();
    else
        frame_show();
    keys_read();
}

/* The frame as a BMP file: 14 bytes of file header, 40 of picture
 * header, then (depth 8) 256 palette entries of blue, green, red, 0, then
 * the rows, the bottom one first, each padded to a multiple of 4 bytes.
 * All numbers little-endian. Depth 32 is kept whole, at 24 bits a pixel. */
static void put4(FILE *f, unsigned long v) { fputc(v & 255, f); fputc(v >> 8 & 255, f); fputc(v >> 16 & 255, f); fputc(v >> 24 & 255, f); }

int gfx_save_picture(const char *name)
{
    int bits = depth == 8 ? 8 : 24, x, y, ok;
    unsigned long line = ((unsigned long)gfx_width * bits / 8 + 3) / 4 * 4, pal = depth == 8 ? 1024 : 0;
    FILE *f = depth && name ? fopen(name, "wb") : 0;
    if (!f)
        return -1;
    fputc('B', f); fputc('M', f);
    put4(f, 54 + pal + line * gfx_height); put4(f, 0); put4(f, 54 + pal);
    put4(f, 40); put4(f, gfx_width); put4(f, gfx_height); put4(f, 1 | bits << 16); put4(f, 0);
    put4(f, line * gfx_height); put4(f, 2835); put4(f, 2835); put4(f, pal / 4); put4(f, 0);
    for (x = 0; x < (int)pal / 4; x++)
        put4(f, palette[x][2] | palette[x][1] << 8 | (unsigned long)palette[x][0] << 16);
    for (y = gfx_height - 1; y >= 0; y--) {
        for (x = 0; x < gfx_width; x++) {
            if (depth == 8)
                fputc(gfx_pixels8[y * gfx_width + x], f);
            else
                fwrite(&gfx_pixels32[y * gfx_width + x], 3, 1, f);   /* blue, green, red: x86 is little-endian */
        }
        for (x = gfx_width * bits / 8; x < (int)line; x++)
            fputc(0, f);
    }
    ok = !ferror(f);
    if (fclose(f) != 0 || !ok) {
        remove(name);
        return -1;
    }
    return 0;
}
