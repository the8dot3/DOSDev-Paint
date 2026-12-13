# DOSDev Paint

DP edits 16 by 16 sprites in DOS. Use it for *Moving your first sprite* or make a four-frame animation for *Animating a firefly*. It works offline and needs no installed copy of DOSDev to run. Use a 386 or later with VGA and a DPMI host such as CWSDPMI.

## Appearance

DP uses the colours from DOSDev Settings > Appearance for menus, borders, keys and the checkerboard. Sprite inks and exported colours stay fixed. The default screen gives you 320x200 VGA. Any larger text screen requests 640x480 VESA true colour. DP falls back to VGA if needed. M changes size for this session and keeps your work and undo history.

When launched from the Projects File menu, Esc or Alt-X returns to DOSDev. File > Exit to DOS stays at the prompt. From a DOS prompt, DP returns there as usual.

Standalone DP defaults to Borland blue. DOSDev sends DOSDEV_PALETTE (16 six-digit RGB values joined together), DOSDEV_THEME (the name shown in Help), DOSDEV_SCREEN (the text size), and DOSDEV_BACK=1 for a direct launch (exit code 100 returns to DOSDev).

## Try it

1. Build with `make` on Linux with DJGPP on PATH, or run `BUILD` in a DOSDev Workbench in this repository. For Linux checks use `make test` with GCC and Python 3.
2. In DOSDev, open Learn, Game development, Moving your first sprite. Press F2 to create HERO. Enter in Projects runs the supplied kite. Space pauses it. Esc leaves.
3. Select HERO in Projects and choose File > Paint HERO.SPR. From DOS, run `DP` in the folder containing MAIN.C and HERO.SPR. A missing HERO.SPR starts a blank canvas.
4. Choose ink, draw, and press E. This saves the artwork, then regenerates HERO.H. Esc leaves. Run `BUILD` followed by `MAIN` in DOS, or use F2 then Enter in Projects.
5. Reopen DP to make another change. To regenerate the header without opening the editor use `DP /EXPORT`. It returns 1 on error.

| Control | Effect |
| --- | --- |
| Arrows, Space, X | Move one pixel, draw, erase |
| Left and right mouse buttons | Draw and erase on the grid |
| C, digits 0 through 9, palette click | Cycle ink or choose a colour. Zero is transparent. |
| F, P | Fill a connected region or pick the colour under the cursor |
| H, V | Flip the sprite left to right or top to bottom |
| T | Turn the sprite 90 degrees clockwise |
| U, R | Undo and redo, up to 32 changes |
| G, Z | Toggle grid and switch between two zoom levels |
| M | Switch between compact VGA and large VESA graphics. |
| F1, F10 | Show keys and current theme, or open menus. Use arrows and Enter or click a command. |
| S or F2, E | Save artwork, or save and export |
| Esc or Alt-X | Exit. If changed, Q discards changes and Esc cancels. |

Each flip or turn acts on the whole canvas, including transparent pixels. The cursor stays in place. A changed picture takes one undo step. A symmetric picture that looks identical keeps its redo history.

The checkerboard represents transparency. The small preview shows the native size. The asterisk indicates unsaved artwork. Saving with S alone leaves the game unchanged until the next export.

## Four-frame sheets

Create FIREFLY from Learn > Game development > Animating a firefly. Run `DP /SHEET` in its DOS project folder. A missing SHEET.ANI starts four clear frames. This mode leaves HERO.SPR and HERO.H alone. Plain `DP` still opens the single sprite.

| Control | Effect |
| --- | --- |
| B, N or click a thumbnail | Select the previous, next or indicated frame |
| D | Replace the next frame with a copy and select it. Frame four wraps to one. |
| A | Preview from the selected frame at 150 ms per pose. A or Esc stops. |
| M | Switch between compact VGA and large VESA graphics. |
| F1, F10 | Show keys and current theme, or open menus. Use arrows and Enter or click a command. |
| S or F2, E | Save SHEET.ANI, or save and generate SHEET.H |

U and R restore edits across the whole sheet. Frame selection and preview leave history intact. Stop playback to edit. After E, rebuild FIREFLY. Space pauses the program and N advances a frame. Use `DP /SHEET /EXPORT` to regenerate the header without opening the editor.

SHEET.ANI consists of four consecutive 266-byte version 1 sprite records, each with its own checksum. The reader requires exactly 1064 bytes. In DX hex view their start offsets are 0000, 010A, 0214 and 031E. A sheet can also hold four independent sprites. Include SHEET.H and use `sheet[pose][row][column]` with pose 0 through 3 and `sheet_rgb` for the palette. Ink zero remains transparent. Playback speed belongs to the program.

## Files and recovery

Keep HERO.SPR with your project and keep handwritten code in MAIN.C. DP checks the signature and checksum of existing files before replacement. If HERO.H was edited, move it aside and export again. Use one editor at a time. Two simultaneous copies of DP cannot reconcile competing edits.

Writes go to HERO.STM (art) or HERO.HTM (header), are read back, then replace the old file via HERO.SBK or HERO.HBK. A pre-existing temporary or backup file blocks the operation. After an interrupted save, copy all candidates to a separate directory before recovery. If HERO.SPR is missing, restore the previous HERO.SBK as HERO.SPR and reopen it. The header can be generated again. Failure to export does not roll back a successful artwork save.

The sheet follows the same checks and recovery steps using SHEET.STM, SHEET.SBK, SHEET.HTM and SHEET.HBK. Keep SHEET.ANI as the editable original. A damaged frame blocks opening or replacing the sheet.

## Integration notes

The first format is deliberately small. The 266 bytes of HERO.SPR are:

| Offset | Bytes | Meaning |
| --- | ---: | --- |
| 0 | 4 | ASCII DPSP |
| 4 | 4 | Version 1, width 16, height 16, transparent index 0 |
| 8 | 256 | Palette indices 0 to 15, top row first, left to right |
| 264 | 2 | Fletcher sums A then B over bytes 0 through 263, initial zero, modulo 255 |

Version 1 uses the fixed palette in ART.C. A different palette or size needs another format version. The C header contains hero_rgb and hero arrays and a final checksum comment. It has DOS line endings. The checksums detect accidental changes.

MAIN.C owns drawing, input and history. ART.C handles files and export. GFX.C, GFX.H and LICENSE.TXT are unchanged from the DOSDev gfx-blank template at 689086a. LICENSE.TXT applies to the graphics layer. The DOSDev build uses the same package layout as a local installation.

## License

DOSDev Paint is free software. You can redistribute it and modify it under the GNU General Public License as published by the Free Software Foundation, either version 2 of the License or, at your option, any later version (GPL-2.0-or-later). It comes without warranty, including any implied warranty of merchantability or fitness for a particular purpose. See [LICENSE](LICENSE) for the full terms.

GFX.C and GFX.H retain their original terms in LICENSE.TXT. Your artwork belongs to you. You may use the generated header data and declarations in your projects for any purpose.

## Installing your own build

Run `make package` with the cross compiler, GCC and Python 3 available. It runs the file tests, then writes `build/dp.ddev` for personal use. In DOSDev, choose Modules > Add a package and select that file. Start a new DOS session. Type `DP` in the project folder or select HERO.SPR in an updated Shell and use File > Open with > Paint (DP). Enter still opens Inspect.

In an updated Inspect, press F2 for the sprite fields. Each row shows sixteen inks. Dots are transparent. Select a row to find the corresponding bytes. The last two bytes hold the checksum. Paint can still be used with older versions of Shell and Inspect by typing DP at the DOS prompt.
