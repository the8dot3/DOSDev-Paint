/* Altered for DOSDev Paint: function keys and Alt-X. */
/* GFX.H - a small graphics layer for DOS programs: a frame buffer you
 * draw into, a palette, the keys and the time. Nothing more: lines,
 * triangles and the rest are yours to write.
 *
 * Part of DOSDev's graphics layer. zlib licence: see LICENSE.TXT in this
 * project. Free for any use: read it, change it, give it away or sell it.
 *
 * Two back ends, one program. GFX.C draws with the PC's own hardware
 * (VGA mode 13h, or VESA for true colour), or, built with GFX_SDL3
 * defined, with SDL3. A line at the top of the Makefile chooses: GFX = vga
 * or GFX = sdl3. In DOS: BUILD, or BUILD SDL3.
 *
 * A program's life: gfx_open, then a loop (read the keys, update, draw
 * into the frame buffer, gfx_show), then gfx_close. Its main() is
 * int main(int argc, char *argv[]), the form SDL3 needs.
 */
#ifndef GFX_H
#define GFX_H

#if defined(GFX_SDL3)
#include <SDL3/SDL_main.h>  /* on DOS, SDL3 sets itself up before main() */
#endif

/* Open the screen: depth 8 (256 colours, a palette; 320x200 only) or
 * depth 32 (true colour; 320x200 or 640x480). Returns 1, or 0 when it
 * can't, and then gfx_error() says why (on the hardware, in lines that
 * fit the 80 columns of DOS's text screen, after "NAME: "). */
int  gfx_open(int width, int height, int depth);
const char *gfx_error(void);
/* Back to text mode. Safe to call twice, or when gfx_open failed. It
 * runs by itself if the program ends without it, by Ctrl+C or a crash. */
void gfx_close(void);

/* The frame buffer: gfx_width * gfx_height pixels, row by row, from the
 * top left. The pixel at (x, y) is [y * gfx_width + x]. One of the two
 * is set, by the depth; the other is 0. */
extern unsigned char *gfx_pixels8;    /* depth 8: a palette index a pixel */
extern unsigned int  *gfx_pixels32;   /* depth 32: 0x00RRGGBB a pixel */
extern int gfx_width, gfx_height;

/* Depth 8: palette entry index (0 to 255) becomes the colour r, g, b
 * (each 0 to 255). It starts as a grey ramp: 0 black, 255 white. */
void gfx_palette(int index, int r, int g, int b);
/* Put the frame buffer on the screen. Call it once a frame. */
void gfx_show(void);

/* Keys: letters and digits are their character ('A', not 'a'), and: */
#define GFX_ENTER  13
#define GFX_ESC    27
#define GFX_SPACE  32
#define GFX_LEFT   256
#define GFX_RIGHT  257
#define GFX_UP     258
#define GFX_DOWN   259
#define GFX_F1     260
#define GFX_F2     261
#define GFX_F10    262
#define GFX_EXIT   263
#define GFX_KEYS   264   /* one more than the highest key */

int  gfx_key(int key);                /* is this key held down? */
int  gfx_pressed(void);               /* the next key pressed, or 0 */
unsigned long gfx_ms(void);           /* milliseconds since gfx_open */

/* Text in an 8x8 character cell, printable ASCII. colour is a palette
 * index at depth 8, 0x00RRGGBB at depth 32. */
void gfx_text(int x, int y, const char *text, unsigned colour);
/* 1: gfx_show adds a line at the top left of each frame: the average
 * and the worst frame time of the last second, and frames a second. */
void gfx_frame_time(int on);

/* Save the frame buffer (what gfx_show shows, without the readout) as a
 * BMP picture named NAME, such as "SHOT0001.BMP": at depth 8 with the
 * palette, at depth 32 in true colour (24 bits). Returns 0, or -1 when
 * the screen isn't open or the file can't be written (none is left). */
int  gfx_save_picture(const char *name);

#endif
