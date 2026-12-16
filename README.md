# DOSDev Paint 0.3.0

Paint (`DP`) is a pixel editor for DOS: sprites, tiles, pictures and
small animations, in 16 or 256 colours, up to 640 x 480. It draws with
the mouse or with the keys alone, and it writes a picture out as a C
header, so a program can have its art compiled in.

It runs on a 386 or later with VGA and a DPMI host such as CWSDPMI. It
needs nothing installed, and nothing from DOSDev, to run.

This version is a new program on the old one's foundations. The first
Paint edited one 16 x 16 sprite under a fixed name. Everything it did
still works the same way, with the same keys and the same files, so the
*Games* lessons read as before. What is new: pictures of any size, any
name, shapes, a selection you can move, an editable palette, any number
of frames, and the ordinary picture formats PCX and BMP.

## Contents

1. Starting it
2. The screen
3. Drawing
4. Inks and the palette
5. Marking, moving, copying
6. Frames and animation
7. Files
8. A picture in your program
9. Every key
10. The files of the first Paint
11. How Paint is made
12. Building and testing
13. What has been tried, and what has not
14. Licence

## 1. Starting it

| Typed at the DOS prompt | Opens |
| --- | --- |
| `DP` | `HERO.SPR`, the sprite of the folder you are in (a clear one if there is none) |
| `DP /SHEET` | `SHEET.ANI`, a sheet of four frames |
| `DP CAT.DPP` | that picture; if there is no such file yet, a clear 32 x 32 one that will be saved under the name |
| `DP CAT.PCX`, `DP CAT.BMP` | a PCX or BMP picture |
| `DP /EXPORT`, `DP /SHEET /EXPORT`, `DP CAT.DPP /EXPORT` | nothing on screen: only writes the C header again (exit code 1 if it can't) |
| `DP /?` | these lines |

In DOSDev, select a project and choose **File > Paint HERO.SPR** or
**Paint SHEET.ANI**. Leaving Paint (Alt+X or Esc) goes back to DOSDev;
**File > Exit to DOS** stays at the DOS prompt in the project's folder.

Paint works in the folder of the picture that is open: that is where
its header is made, and where the file dialog starts.

## 2. The screen

```
 File  Edit  Tools  Image  Frames  Help
+------+----------------------------+---------+
| Pen  |                            | palette |
| Line |                            |         |
| Box  |        the picture,        | ink 9   |
| Oval |         magnified          | 2nd 0   |
| Fill |                            |         |
| Pick |                            | the     |
|Select|                            | picture |
|      |                            | at its  |
| Solid+----------------------------+ real    |
|      | the frames, when several   | size    |
+------+----------------------------+---------+
 F1 Keys F2 Save F3 Open F10 Menu    name size x,y zoom frame
```

Paint uses a 640 x 480 screen in true colour when the display has one
(VESA), and 320 x 200 otherwise. **M** changes between them. Every part
is there on both; the small one just has less room. Colours of the
menus and panels are DOSDev's theme when started from DOSDev, and blue
otherwise. The picture's own colours never change with the theme.

The grey checkerboard is not paint: it is where the picture is
see-through (ink 0).

The bottom right shows the file's name (with `*` when there are changes
not yet saved), the picture's size, the cursor's place, the zoom, and
which frame of how many.

## 3. Drawing

The **cursor** is the framed pixel. It follows the mouse over the
picture, and the arrow keys move it, so everything can be done either
way.

| Tool | Key | With the mouse | With the keys |
| --- | --- | --- | --- |
| Pen | K | hold a button and move | Space paints the cursor's pixel |
| Line | L | press at one end, let go at the other | Space at one end, arrows, Space at the other |
| Box | W | press at one corner, let go at the other | the same |
| Oval | O | the corners of the box it fits in | the same |
| Fill | | press inside the area | F fills from the cursor |
| Pick | | press on the colour wanted | P picks up the cursor's ink |
| Select | Y | see section 5 | Space at two corners |

The **left button** draws with the ink, the **right button** with the
second ink. The second ink starts as ink 0, the see-through one, so the
right button rubs out. **X** rubs out the cursor's pixel.

**I** (the *Solid* button) makes boxes and ovals filled in.

While a shape is being dragged it is drawn for real, and drawn again
each time the mouse moves; **Esc** before letting go gives it up.

**U** undoes, **R** redoes: up to 32 steps, fewer for very big
pictures. Undo covers everything: paint, frames added or deleted, a
new size, a changed colour.

**Z** (or `+`, or the wheel) zooms in, **-** zooms out. *Image > Whole
picture in view* picks the biggest zoom that shows all of it. When the
picture is bigger than the view, the view follows the cursor:
Ctrl+arrows move it 8 pixels at a time. **G** turns the grid lines on
and off (they show from zoom 4 up).

## 4. Inks and the palette

A picture does not hold colours. Each pixel holds an **ink**, a number,
and the **palette** says what colour each ink is. A new picture has 16
inks. *Image > 256 colours* gives it 256 (and takes them away again, if
no pixel uses an ink above 15).

- Press a palette square with the left button to make it the ink, with
  the right button to make it the second ink.
- **0** to **9** choose inks 0 to 9. **C** steps to the next ink.
- **Q** swaps the ink and the second ink.
- **J**, or a double press on a palette square, changes the ink's
  colour: three bars for red, green and blue. Arrows move a bar by 1,
  PgUp and PgDn by 16, or drag with the mouse. The picture behind the
  dialog shows the new colour as the bars move, because every pixel of
  that ink changes at once. That is the point of a palette.

Ink 0 is special in one way only: it is the see-through ink. Paint
shows it as the checkerboard, a piece put down does not cover anything
with it, and programs that draw sprites skip it.

## 5. Marking, moving, copying

With **Select** (Y), drag a rectangle. It gets a dashed edge. Then:

- **Drag it** (press inside the dashes and move): the pixels lift out
  and float over the picture. Let go, press again, move again; nothing
  is fixed yet. With the keys, the arrows move a floating piece.
- **Enter**, or starting a new marking, or choosing another tool, puts
  the piece down where it is. Its ink-0 pixels cover nothing, so a
  sprite can be laid over a background.
- **Esc** puts it back where it came from.
- **Ctrl+C** copies, **Ctrl+X** cuts, **Ctrl+V** pastes (the piece
  appears floating at the cursor, to be moved into place).
- **Del** clears what is marked. **Ctrl+A** marks the whole frame.
- **H**, **V** and **T** flip the piece left to right, top to bottom,
  and turn it a quarter clockwise.

With nothing marked, H, V and T act on the whole frame. (Only a square
picture can turn as a whole.) With nothing marked, Ctrl+C copies the
whole frame, which is how to carry a frame to another picture.

## 6. Frames and animation

A picture can have up to 64 frames, all of one size. When it has more
than one, they show small along the bottom; press one to work on it.

| Key | Does |
| --- | --- |
| N, B | the next frame, the one before |
| Ins | a new clear frame after this one |
| D | a copy of this frame after this one |
| A | play; any key stops |

*Frames > Delete this frame*, *Speed...* (how many milliseconds each
frame shows; 150 is lively) and *Ghost of the frame before* are in the
menu. The ghost shows the previous frame faintly through the
see-through parts of this one, so a movement can be drawn a little
further each time.

The usual way to animate: draw the first pose, press D, change the copy
a little, press D again. Press A now and then to see it move.

## 7. Files

**F2** or **S** saves. **F3** opens. *File > Save as* gives the picture
a new name, and its ending chooses the format:

| Ending | Holds | For |
| --- | --- | --- |
| `.DPP` | everything: all frames, the palette, the speed | work in progress, animations. Paint's own format |
| `.PCX` | one frame, 256 colours | DOS paint programs, and many DOS libraries read it |
| `.BMP` | one frame, 256 colours | every modern program opens it |

Paint reads PCX files of 256 colours, and BMP files of 16 or 256
colours that are not packed. A picture in millions of colours must be
turned into 256 by the program it came from first.

A file is never written over the old one directly. The new one is
written beside it under the ending `.TMP` and takes the old one's place
only when it is complete, so a full disk can't cost you the picture.

### The .DPP format

It is simple on purpose, so that your own programs can read it. Numbers
of two bytes are low byte first.

| Offset | Bytes | What |
| --- | ---: | --- |
| 0 | 4 | the letters `DPP1` |
| 4 | 2 | width |
| 6 | 2 | height |
| 8 | 2 | frames |
| 10 | 2 | colours: 16 or 256 |
| 12 | 2 | milliseconds a frame |
| 14 | 2 | 0 |
| 16 | colours x 3 | the palette: red, green, blue, each 0 to 255 |
| then | frames x height x width | the pixels: an ink each, row by row, frame by frame |

Reading one takes a dozen lines:

```c
unsigned char head[16], rgb[256][3], *pixels;
FILE *f = fopen("CAT.DPP", "rb");
fread(head, 1, 16, f);
int w = head[4] + head[5] * 256, h = head[6] + head[7] * 256;
int frames = head[8] + head[9] * 256;
int colours = head[10] + head[11] * 256;
fread(rgb, 3, colours, f);
pixels = malloc((long)w * h * frames);
fread(pixels, 1, (long)w * h * frames, f);
fclose(f);
/* pixel x, y of frame n is pixels[(n * h + y) * w + x] */
```

(A real program checks that `fopen` and `malloc` worked.)

## 8. A picture in your program

**E** saves the picture and writes a C header beside it. `CAT.DPP`
makes `CAT.H`:

```c
enum { cat_w = 32, cat_h = 32, cat_frames = 4, cat_ms = 150 };
static const unsigned char cat_rgb[16][3] = { ... };   /* the palette */
static const unsigned char cat[4][32][32] = { ... };   /* [frame][row][column] */
```

A picture of one frame is `cat[32][32]`. Include the header and the
picture is part of your program, with no file to load and nothing to go
missing:

```c
#include "CAT.H"

for (y = 0; y < cat_h; y++)
    for (x = 0; x < cat_w; x++)
        if (cat[frame][y][x])                     /* ink 0: see-through */
            put_pixel(at_x + x, at_y + y, cat[frame][y][x]);
```

Give the program the same palette (`cat_rgb`) and the inks are the same
colours as in Paint. VGA wants each of red, green and blue from 0 to
63: divide by 4.

Paint replaces a header it made earlier. It never replaces a file of
that name that it didn't make.

## 9. Every key

| Key | Does |
| --- | --- |
| Arrows | move the cursor (a floating piece, when there is one) |
| Ctrl+Arrows | 8 pixels at a time |
| Space | the tool, at the cursor |
| X | rub out the cursor's pixel |
| F, P | fill from the cursor; pick up the cursor's ink |
| 0 to 9, C | choose an ink; the next ink |
| Q | swap the ink and the second ink |
| J | change the ink's colour |
| K, L, W, O, Y | Pen, Line, Box, Oval, Select |
| I | boxes and ovals solid, or not |
| U, R | undo, redo |
| H, V, T | flip left to right, flip top to bottom, turn |
| Ctrl+X, Ctrl+C, Ctrl+V | cut, copy, paste |
| Del, Ctrl+A | clear what is marked; mark everything |
| Enter | put the floating piece down |
| G | grid |
| Z or +, - | zoom in, zoom out |
| M | the other screen size |
| N, B | next frame, the one before |
| Ins, D | new frame, copy of this frame |
| A | play |
| F2 or S | save |
| E | save, and write the C header |
| F3 | open |
| F1 | the keys |
| Alt+L | the Learner |
| F10 | the menus |
| Esc | give up what is being done; otherwise leave Paint |
| Alt+X | leave Paint |

Leaving with changes not saved asks first: Save, Discard or Cancel.

### The Learner

Alt+L (Help > The Learner) opens the Learner over Paint: a place to
read without leaving. It is the same Learner as in DE and DS. It shows
the lesson of the project Paint was started in, a step at a time, or
its list: the project's README and notes and, in DOSDev, every
tutorial, guide and manual. Space reads on; Right and Left turn the
step; C shows the list; Esc, or Alt+L again, closes it. The step you
were on is kept, and it is the same place DE's Learner opens at.

## 10. The files of the first Paint

`HERO.SPR` and `SHEET.ANI` are what the lessons *Moving your first
sprite* and *Animating a firefly* use, and their programs include
`HERO.H` and `SHEET.H`. Paint keeps these files exactly as they were:

- 16 x 16, inks 0 to 15, a fixed palette;
- `HERO.SPR` one frame, `SHEET.ANI` exactly four;
- in a sheet, **D** copies this frame *over* the next one (after the
  fourth comes the first), since frames can't be added.

So in such a picture the size, the palette and the number of frames
can't be changed; Paint says so when asked. To go further, use *File >
Save as* and give the picture a name ending `.DPP`. It is then a
picture like any other, and the sprite file stays as it was.

`HERO.SPR` is 266 bytes:

| Offset | Bytes | What |
| --- | ---: | --- |
| 0 | 4 | the letters `DPSP` |
| 4 | 4 | version 1, width 16, height 16, see-through ink 0 |
| 8 | 256 | inks 0 to 15, top row first |
| 264 | 2 | Fletcher sums A then B over bytes 0 to 263, modulo 255 |

`SHEET.ANI` is four of those in a row, 1064 bytes. Both, and their
headers, are written with extra care: checked before they are replaced,
written under a temporary name (`HERO.STM`, `HERO.HTM`, `SHEET.STM`,
`SHEET.HTM`), read back, and swapped in by way of a backup name
(`.SBK`, `.HBK`). A header that was edited by hand is not replaced:
move it away and export again. If a save is interrupted and
`HERO.SPR` is gone, the `.SBK` file is the old sprite; rename it.

## 11. How Paint is made

The source comes with it (DOSDev ships it beside this manual), and it
is written to be read.

| File | Lines | Holds |
| --- | ---: | --- |
| `DOC.H`, `DOC.C` | 590 | The picture: frames, the palette, lines, boxes, ovals, fill, pieces, undo. No screen, no DOS: plain C |
| `FORMATS.H`, `FORMATS.C` | 570 | Reading and writing `.DPP`, `.PCX`, `.BMP`, and the C header |
| `ART.H`, `ART.C` | 230 | The first Paint's `HERO.SPR` and `SHEET.ANI`, unchanged |
| `DL.H`, `DL.C`, `DLTKG.H`, `DLTKG.C` | 2,300 | DL, the DOSDev Learner, from its own repository, unchanged: reading documents, and its window in a TKG program. `DLLICENS.TXT` is its licence |
| `MAIN.C` | 1400 | The screen, the tools, the menus, the keys |
| `TKG.H`, `TKG.C`, `TKGDOS.C`, `TK.H` | | TKG, the DOSDev Toolkit for graphics screens: the menu bar, dialogs, mouse, themes. Copied unchanged from the Toolkit |

Some things worth looking at:

- **`draw_line` in `DOC.C`** is Bresenham's line in ten lines, with a
  comment that says why it works.
- **`flood`** is a fill without recursion: a list of pixels still to
  look at.
- **`draw_oval`** asks, for each row, how far the oval reaches, and
  explains how an outline is kept free of gaps.
- **Undo** remembers the whole picture before each change. That is the
  simplest undo there is, it cannot be wrong, and for pictures of this
  size it costs almost nothing.
- **A dragged shape** (`tool_move` in `MAIN.C`) is not a preview: the
  frame is put back as it was and the shape drawn again, every time the
  mouse moves.
- **`cmd_edit_ink`** is a dialog built by hand on TKG: the whole screen
  is redrawn under it each time round, which is why the picture shows
  the colour changing.
- **`pcx_load` and `pcx_save`** show run-length packing, the simplest
  kind of compression.

## 12. Building and testing

On Linux, with DJGPP's cross compiler on the `PATH`:

```
make            # DP.EXE
make test       # the tests (gcc and python3)
make package    # both, then build/dp.ddev for DOSDev
```

In DOS with DJGPP (the DOSDev Workbench), in this folder: `BUILD`.

`make test` runs three things, all on Linux:

1. `tests/FILES.C` and `tests/check.py`: the first Paint's files, down
   to the byte, and that a damaged file or a hand-edited header is
   never replaced.
2. `tests/DOCTEST.C`: the picture and the formats. Shapes are counted
   pixel by pixel, pieces are turned four times, undo and redo are
   walked back and forth, every format is written and read again.
3. `tests/UITEST.C`: Paint itself, run from start to end by a script
   of keys and mouse presses on a pretend machine (`tests/TKGHOST.C`,
   from the Toolkit), after which the files it saved are read and
   checked.

To add your build to DOSDev: *Modules > Add a package*, and choose
`build/dp.ddev`.

## 13. What has been tried, and what has not

Tried in DOSBox-X, by eye: both screen sizes; the pen, an oval, a
marked piece dragged; the menus; the colour dialog on a 256-colour
picture; the lessons' kite (`HERO.SPR`) and firefly (`SHEET.ANI`)
opened, changed, saved and exported; the frames played, with the ghost.
The Learner (Alt+L) on the big screen: a lesson, a step with code, the
list.

Not tried: a real PC or video card; a mouse wheel; the Learner on the
320 x 200 screen (the tests draw it on Linux); pictures near the
largest size (they are tested on Linux, not for speed in DOS); PCX and
BMP files made by other programs (Paint's own are read back in the
tests, and the formats are followed as documented, but other programs
write variants).

## 14. Licence

DOSDev Paint is free software under the GNU General Public License,
version 2 or (at your option) any later version: see [LICENSE](LICENSE).
It comes without any warranty.

TKG and `TK.H` are parts of TK, the DOSDev Toolkit, under the zlib
licence: see `TKLICENS.TXT`.

Your pictures are yours. So are the headers Paint writes from them: use
them in any program, for any purpose.
