/* FORMATS.H - reading and writing picture files, and the C header a
 * program includes to have a picture compiled in.
 *
 * Part of DOSDev Paint. GPL-2.0-or-later: see LICENSE.
 *
 * Every call returns NULL when it worked, or a sentence that says what
 * went wrong, ready to show.
 */
#ifndef FORMATS_H
#define FORMATS_H
#include "DOC.H"

/* The name without its folder: "C:\ART\CAT.DPP" gives "CAT.DPP". */
const char *file_base(const char *path);
/* The kind of file a name means (KIND_DPP ...), or -1 for none Paint
 * knows. HERO.SPR and SHEET.ANI are known by their whole names. */
int file_kind(const char *path);

/* Read a picture. d is filled in (and must be freed with doc_free) only
 * when NULL is returned. HERO.SPR and SHEET.ANI are looked for in the
 * current folder, and a missing one gives a clear new picture. */
const char *pic_load(Doc *d, const char *path);
/* Write it, in the format its ending names. .PCX and .BMP hold the
 * frame being worked on; .DPP holds everything. */
const char *pic_save(const Doc *d, const char *path);
/* NULL if the picture can be kept in HERO.SPR (KIND_SPRITE) or
 * SHEET.ANI (KIND_SHEET), or the reason it can't. */
const char *old_rules(const Doc *d, int kind);

/* Write the picture as a C header beside it: CAT.DPP makes CAT.H, with
 *     enum { cat_w, cat_h, cat_frames, cat_ms };
 *     cat_rgb[colours][3]              the palette
 *     cat[h][w]                        one frame, or
 *     cat[frames][h][w]                several
 * made (40 bytes) gets the header's name. HERO.SPR and SHEET.ANI make
 * HERO.H and SHEET.H exactly as the first Paint did. */
const char *pic_export(const Doc *d, const char *path, char *made);

#endif
