# DOSDev Paint

DP is an experimental DOS sprite editor for the *Moving your first sprite* lesson. It edits a single 16 by 16 sprite in the current folder. It works offline and needs no installed copy of DOSDev to run. Use a 386 or later with VGA and a DPMI host such as CWSDPMI.

## Try it

1. Build with `make` on Linux with DJGPP on PATH, or run `BUILD` in a DOSDev Workbench in this repository. For Linux checks use `make test` with GCC and Python 3.
2. In DOSDev, open Learn, Game development, Moving your first sprite. Press F2 to create HERO. Enter in Projects runs the supplied kite. Space pauses it. Esc leaves.
3. Put DP.EXE on your DOS path or copy it to the project folder. Run `DP` in the folder containing MAIN.C and HERO.SPR. A missing HERO.SPR starts a blank canvas.
4. Choose ink, draw, and press E. This saves the artwork, then regenerates HERO.H. Esc leaves. Run `BUILD` followed by `MAIN` in DOS, or use F2 then Enter in Projects.
5. Reopen DP to make another change. To regenerate the header without opening the editor use `DP /EXPORT`. It returns 1 on error.

| Control | Effect |
| --- | --- |
| Arrows, Space, X | Move one pixel, draw, erase |
| Left and right mouse buttons | Draw and erase on the grid |
| C, digits 0 through 9, palette click | Cycle ink or choose a colour. Zero is transparent. |
| F, P | Fill a connected region or pick the colour under the cursor |
| U, R | Undo and redo, up to 32 changes |
| G, Z | Toggle grid and switch between two zoom levels |
| S, E | Save artwork, or save and export |
| Esc | Exit. If changed, Q discards changes and Esc cancels. |

The checkerboard represents transparency. The small preview shows the native size. The asterisk indicates unsaved artwork. Saving with S alone leaves the game unchanged until the next export.

## Files and recovery

Keep HERO.SPR with your project and keep handwritten code in MAIN.C. DP checks the signature and checksum of existing files before replacement. If HERO.H was edited, move it aside and export again. Use one editor at a time. Two simultaneous copies of DP cannot reconcile competing edits.

Writes go to HERO.STM (art) or HERO.HTM (header), are read back, then replace the old file via HERO.SBK or HERO.HBK. A pre-existing temporary or backup file blocks the operation. After an interrupted save, copy all candidates to a separate directory before recovery. If HERO.SPR is missing, restore the previous HERO.SBK as HERO.SPR and reopen it. The header can be generated again. Failure to export does not roll back a successful artwork save.

## Integration notes

The first format is deliberately small. The 266 bytes of HERO.SPR are:

| Offset | Bytes | Meaning |
| --- | ---: | --- |
| 0 | 4 | ASCII DPSP |
| 4 | 4 | Version 1, width 16, height 16, transparent index 0 |
| 8 | 256 | Palette indices 0 to 15, top row first, left to right |
| 264 | 2 | Fletcher sums A then B over bytes 0 through 263, initial zero, modulo 255 |

Version 1 uses the fixed palette in ART.C. A different palette or size needs another format version. The C header contains hero_rgb and hero arrays and a final checksum comment. It has DOS line endings. The checksums detect accidental changes.

MAIN.C owns drawing, input and history. ART.C handles files and export. GFX.C, GFX.H and LICENSE.TXT are unchanged from the DOSDev gfx-blank template at 689086a. LICENSE.TXT applies to the graphics layer. The prototype has no package, installer or automatic file association yet.
