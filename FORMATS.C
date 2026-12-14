/* FORMATS.C - reading and writing picture files. FORMATS.H says what
 * each call does. Like DOC.C this is plain C, tested on any machine.
 *
 * Part of DOSDev Paint. GPL-2.0-or-later: see LICENSE.
 *
 * The kinds, by the file's ending:
 *   .DPP  Paint's own: every frame, the palette, the speed. The only
 *         kind that keeps an animation.
 *   .PCX  the DOS paint programs' format: 256 colours, one frame.
 *   .BMP  Windows' format, which every modern program opens: 256
 *         colours, one frame.
 *   HERO.SPR and SHEET.ANI: the 16 x 16 sprite files of the first
 *         Paint, which the Games lessons use. ART.C reads and writes
 *         them, as it always has.
 *
 * Numbers of more than one byte are written low byte first ("little
 * endian"), as PCs keep them: 300 is the bytes 2C 01.
 */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "FORMATS.H"
#include "ART.H"

/* ---- small helpers ------------------------------------------------------------ */

static int get16(const unsigned char *p) { return p[0] | p[1] << 8; }
static long get32(const unsigned char *p) { return get16(p) | (long)get16(p + 2) << 16; }
static void put16(unsigned char *p, int v) { p[0] = (unsigned char)v; p[1] = (unsigned char)(v >> 8); }
static void put32(unsigned char *p, long v) { put16(p, (int)(v & 0xffff)); put16(p + 2, (int)(v >> 16)); }

const char *file_base(const char *path)
{
    const char *p = path + strlen(path);
    while (p > path && p[-1] != '/' && p[-1] != '\\' && p[-1] != ':')
        p--;
    return p;
}

static int same_name(const char *a, const char *b)
{
    for (; *a && *b; a++, b++)
        if (toupper((unsigned char)*a) != toupper((unsigned char)*b))
            return 0;
    return !*a && !*b;
}

int file_kind(const char *path)
{
    const char *base = file_base(path), *dot = strrchr(base, '.');
    if (same_name(base, "HERO.SPR")) return KIND_SPRITE;
    if (same_name(base, "SHEET.ANI")) return KIND_SHEET;
    if (dot && same_name(dot, ".PCX")) return KIND_PCX;
    if (dot && same_name(dot, ".BMP")) return KIND_BMP;
    if (dot && same_name(dot, ".DPP")) return KIND_DPP;
    return -1;
}

/* A whole file into memory. *n gets its length. NULL if it can't be
 * read, is empty, or is bigger than any picture Paint could hold. */
static unsigned char *read_file(const char *path, long *n)
{
    FILE *f = fopen(path, "rb");
    unsigned char *data = NULL;
    long size;
    if (!f)
        return NULL;
    if (fseek(f, 0, SEEK_END) == 0 && (size = ftell(f)) > 0 && size <= MAX_BYTES + 4096L
        && fseek(f, 0, SEEK_SET) == 0 && (data = malloc((size_t)size)) != NULL) {
        if (fread(data, 1, (size_t)size, f) == (size_t)size)
            *n = size;
        else {
            free(data);
            data = NULL;
        }
    }
    fclose(f);
    return data;
}

/* A file is never written over the old one. It is written beside it,
 * under a name ending .TMP, and only when every byte is safely there
 * does it take the old one's place. A full disk or a crash half way
 * leaves the old picture as it was. (DOS can't rename onto a name that
 * is taken, so the old file is removed just before.) */
static const char *write_file(const char *path, const unsigned char *head, long nhead,
                              const unsigned char *body, long nbody)
{
    static char tmp[300];
    const char *dot = strrchr(file_base(path), '.');
    int stem = dot ? (int)(dot - path) : (int)strlen(path);
    FILE *f;
    int ok;
    if (stem > 280)
        return "The name is too long.";
    snprintf(tmp, sizeof tmp, "%.*s.TMP", stem, path);
    f = fopen(tmp, "wb");
    if (!f)
        return "The file can't be made here.";
    ok = fwrite(head, 1, (size_t)nhead, f) == (size_t)nhead
        && (nbody == 0 || fwrite(body, 1, (size_t)nbody, f) == (size_t)nbody);
    if (fclose(f) != 0 || !ok) {
        remove(tmp);
        return "The disk is full, or can't be written. The old file is as it was.";
    }
    remove(path);
    if (rename(tmp, path) != 0)
        return "The new file is there under the ending .TMP, but couldn't be given its name.";
    return NULL;
}

/* ---- .DPP: Paint's own -------------------------------------------------------- */
/* 16 bytes, then the palette, then the frames:
 *    0  "DPP1"
 *    4  width           (2 bytes)
 *    6  height          (2)
 *    8  frames          (2)
 *   10  colours         (2: 16 or 256)
 *   12  ms a frame      (2)
 *   14  0               (2, kept for later)
 *   16  the palette: colours x 3 bytes (red, green, blue, 0 to 255)
 *   ..  the frames: frames x height x width bytes, an ink each
 * The file's length must be exactly what these numbers make it. */

static const char *dpp_load(Doc *d, const unsigned char *data, long n)
{
    int w, h, frames, colours, i;
    long at;
    if (n < 16 || memcmp(data, "DPP1", 4))
        return "This isn't a Paint picture (.DPP).";
    w = get16(data + 4);
    h = get16(data + 6);
    frames = get16(data + 8);
    colours = get16(data + 10);
    if (!doc_fits(w, h, frames) || (colours != 16 && colours != 256)
        || n != 16 + colours * 3L + (long)w * h * frames)
        return "This Paint picture is damaged: its length doesn't fit its size.";
    if (doc_new(d, w, h) != 0)
        return "There isn't enough memory for this picture.";
    d->colours = colours;
    d->ms = get16(data + 12) ? get16(data + 12) : 150;
    memcpy(d->rgb, data + 16, (size_t)colours * 3);
    at = 16 + colours * 3L;
    for (i = 0; i < frames; i++) {
        if (i > 0 && frame_add(d, 0) != 0) {
            doc_free(d);
            return "There isn't enough memory for this picture.";
        }
        memcpy(d->frame[i], data + at, (size_t)w * h);
        at += (long)w * h;
    }
    d->at = 0;
    return NULL;
}

static const char *dpp_save(const Doc *d, const char *path)
{
    long head = 16 + d->colours * 3L, body = (long)d->w * d->h * d->frames;
    unsigned char *data = malloc((size_t)(head + body));
    const char *e;
    int i;
    if (!data)
        return "There isn't enough memory to save.";
    memcpy(data, "DPP1", 4);
    put16(data + 4, d->w);
    put16(data + 6, d->h);
    put16(data + 8, d->frames);
    put16(data + 10, d->colours);
    put16(data + 12, d->ms);
    put16(data + 14, 0);
    memcpy(data + 16, d->rgb, (size_t)d->colours * 3);
    for (i = 0; i < d->frames; i++)
        memcpy(data + head + (long)i * d->w * d->h, d->frame[i], (size_t)d->w * d->h);
    e = write_file(path, data, head + body, NULL, 0);
    free(data);
    return e;
}

/* ---- .PCX --------------------------------------------------------------------- */
/* A header of 128 bytes; then the pixels, packed row by row; then, for
 * 256 colours, a byte 12 and the palette (768 bytes) at the very end.
 *
 * The packing ("run-length"): a byte of 192 or more says "the next
 * byte, this many times" (the count is the byte minus 192, so 1 to
 * 63); any other byte is one pixel. A pixel that is itself 192 or more
 * must be written as a run of one. Rows of one colour pack very small. */

static const char *pcx_load(Doc *d, const unsigned char *data, long n)
{
    int w, h, line, x, y;
    long at = 128;
    if (n < 128 + 769 || data[0] != 10 || data[2] != 1)
        return "This isn't a PCX picture Paint can read.";
    if (data[3] != 8 || data[65] != 1)
        return "Paint reads PCX pictures of 256 colours only.";
    w = get16(data + 8) - get16(data + 4) + 1;
    h = get16(data + 10) - get16(data + 6) + 1;
    line = get16(data + 66);                            /* bytes a row, which may be more than the width */
    if (!doc_fits(w, h, 1) || line < w)
        return "This PCX picture is bigger than Paint can hold (640 x 480).";
    if (doc_new(d, w, h) != 0)
        return "There isn't enough memory for this picture.";
    for (y = 0; y < h; y++)
        for (x = 0; x < line; ) {
            int count = 1, value;
            if (at >= n)
                break;
            value = data[at++];
            if (value >= 192) {
                count = value - 192;
                if (at >= n)
                    break;
                value = data[at++];
            }
            for (; count > 0 && x < line; count--, x++)
                if (x < w)
                    d->frame[0][y * w + x] = (unsigned char)value;
        }
    if (data[n - 769] == 12)
        memcpy(d->rgb, data + n - 768, 768);
    d->colours = 256;
    d->kind = KIND_PCX;
    return NULL;
}

static const char *pcx_save(const Doc *d, const char *path)
{
    unsigned char head[128], *body;
    int line = d->w + (d->w & 1), x, y;                 /* rows are an even number of bytes */
    long n = 0;
    const char *e;
    const unsigned char *f = d->frame[d->at];
    body = malloc((size_t)line * 2 * d->h + 769);       /* the worst case: every pixel a run of one */
    if (!body)
        return "There isn't enough memory to save.";
    memset(head, 0, sizeof head);
    head[0] = 10;                                       /* "this is a PCX" */
    head[1] = 5;                                        /* version 5: with a 256-colour palette */
    head[2] = 1;                                        /* packed */
    head[3] = 8;                                        /* bits a pixel */
    put16(head + 8, d->w - 1);
    put16(head + 10, d->h - 1);
    put16(head + 12, 72);                               /* dots an inch: nobody minds */
    put16(head + 14, 72);
    head[65] = 1;                                       /* one plane */
    put16(head + 66, line);
    put16(head + 68, 1);                                /* the palette is colour */
    for (y = 0; y < d->h; y++)
        for (x = 0; x < line; ) {
            int value = x < d->w ? f[y * d->w + x] : 0, count = 1;
            while (count < 63 && x + count < line && (x + count < d->w ? f[y * d->w + x + count] : 0) == value)
                count++;
            if (count > 1 || value >= 192)
                body[n++] = (unsigned char)(192 + count);
            body[n++] = (unsigned char)value;
            x += count;
        }
    body[n++] = 12;
    memcpy(body + n, d->rgb, 768);
    n += 768;
    e = write_file(path, head, sizeof head, body, n);
    free(body);
    return e;
}

/* ---- .BMP --------------------------------------------------------------------- */
/* A file header of 14 bytes ("BM", the file's length, where the pixels
 * start), an information header of 40 (width, height, bits a pixel
 * ...), the palette (4 bytes a colour: blue, green, red, 0), then the
 * pixels. Two things to know: the rows are stored bottom row first,
 * and each row is padded to a multiple of 4 bytes. */

static const char *bmp_load(Doc *d, const unsigned char *data, long n)
{
    long start, w, h, used;
    int bits, x, y, i, top_down = 0, line;
    if (n < 54 || data[0] != 'B' || data[1] != 'M' || get32(data + 14) < 40)
        return "This isn't a BMP picture Paint can read.";
    start = get32(data + 10);
    w = get32(data + 18);
    h = get32(data + 22);
    bits = get16(data + 28);
    if (h < 0) {                                        /* a negative height: top row first */
        h = -h;
        top_down = 1;
    }
    if ((bits != 8 && bits != 4) || get32(data + 30) != 0)
        return "Paint reads BMP pictures of 16 or 256 colours, not packed.\n"
               "Save this one with 256 colours in the program it came from.";
    if (w < 1 || h < 1 || !doc_fits((int)w, (int)h, 1))
        return "This BMP picture is bigger than Paint can hold (640 x 480).";
    line = (int)((w * bits + 31) / 32 * 4);
    if (start < 54 || start + (long)line * h > n)
        return "This BMP picture is damaged: it is shorter than it says.";
    if (doc_new(d, (int)w, (int)h) != 0)
        return "There isn't enough memory for this picture.";
    used = get32(data + 46);
    if (used <= 0 || used > (1L << bits))
        used = 1L << bits;
    for (i = 0; i < used && 14 + get32(data + 14) + i * 4L + 3 < n; i++) {
        const unsigned char *c = data + 14 + get32(data + 14) + i * 4L;
        d->rgb[i][0] = c[2];
        d->rgb[i][1] = c[1];
        d->rgb[i][2] = c[0];
    }
    for (y = 0; y < h; y++) {
        const unsigned char *row = data + start + (long)line * (top_down ? y : h - 1 - y);
        for (x = 0; x < w; x++)
            d->frame[0][y * w + x] = bits == 8 ? row[x]
                : (unsigned char)(x & 1 ? row[x / 2] & 15 : row[x / 2] >> 4);
    }
    d->colours = bits == 8 ? 256 : 16;
    d->kind = KIND_BMP;
    return NULL;
}

static const char *bmp_save(const Doc *d, const char *path)
{
    int line = (d->w + 3) / 4 * 4, i, y;
    long head = 54 + 256 * 4L, body = (long)line * d->h;
    unsigned char *data = calloc((size_t)(head + body), 1);
    const char *e;
    if (!data)
        return "There isn't enough memory to save.";
    data[0] = 'B';
    data[1] = 'M';
    put32(data + 2, head + body);
    put32(data + 10, head);
    put32(data + 14, 40);
    put32(data + 18, d->w);
    put32(data + 22, d->h);
    put16(data + 26, 1);
    put16(data + 28, 8);
    put32(data + 34, body);
    put32(data + 46, 256);
    for (i = 0; i < 256; i++) {
        data[54 + i * 4] = d->rgb[i][2];
        data[54 + i * 4 + 1] = d->rgb[i][1];
        data[54 + i * 4 + 2] = d->rgb[i][0];
    }
    for (y = 0; y < d->h; y++)
        memcpy(data + head + (long)line * (d->h - 1 - y), d->frame[d->at] + y * d->w, (size_t)d->w);
    e = write_file(path, data, head + body, NULL, 0);
    free(data);
    return e;
}

/* ---- the first Paint's sprite files -------------------------------------------- */
/* ART.C reads and writes HERO.SPR and SHEET.ANI in the current folder,
 * with its own checks. Here they are only carried between its Sprite
 * and Paint's Doc. */

static const char *old_load(Doc *d, int kind)
{
    Sheet sheet;
    const char *e;
    int i, n = kind == KIND_SHEET ? FRAMES : 1;
    memset(&sheet, 0, sizeof sheet);
    e = kind == KIND_SHEET ? load_sheet(&sheet) : load_art(&sheet.frame[0]);
    if (e && strncmp(e, "No ", 3))                      /* "No HERO.SPR": a new one is started */
        return kind == KIND_SHEET ? "SHEET.ANI is damaged, or not a sprite sheet."
                                  : "HERO.SPR is damaged, or not a sprite.";
    if (doc_new(d, SIDE, SIDE) != 0)
        return "There isn't enough memory for this picture.";
    for (i = 0; i < n; i++) {
        if (i > 0 && frame_add(d, 0) != 0) {
            doc_free(d);
            return "There isn't enough memory for this picture.";
        }
        memcpy(d->frame[i], sheet.frame[i].pixel, SIDE * SIDE);
    }
    d->at = 0;
    d->kind = kind;
    return NULL;
}

const char *old_rules(const Doc *d, int kind)
{
    int i, f;
    if (d->w != SIDE || d->h != SIDE)
        return "HERO.SPR and SHEET.ANI hold 16 x 16 pictures only.\nSave this one as a .DPP.";
    if (d->frames != (kind == KIND_SHEET ? FRAMES : 1))
        return kind == KIND_SHEET ? "SHEET.ANI holds exactly four frames.\nSave this one as a .DPP."
                                  : "HERO.SPR holds one frame.\nSave this one as a .DPP.";
    if (memcmp(d->rgb, first_rgb, sizeof first_rgb))
        return "HERO.SPR and SHEET.ANI have a fixed palette.\nSave this one as a .DPP to keep its colours.";
    for (f = 0; f < d->frames; f++)
        for (i = 0; i < SIDE * SIDE; i++)
            if (d->frame[f][i] > 15)
                return "HERO.SPR and SHEET.ANI hold inks 0 to 15 only.\nSave this one as a .DPP.";
    return NULL;
}

static void old_pack(const Doc *d, Sheet *sheet)
{
    int i;
    memset(sheet, 0, sizeof *sheet);
    for (i = 0; i < d->frames && i < FRAMES; i++)
        memcpy(sheet->frame[i].pixel, d->frame[i], SIDE * SIDE);
}

static const char *old_save(const Doc *d, int kind)
{
    Sheet sheet;
    const char *e = old_rules(d, kind);
    if (e)
        return e;
    old_pack(d, &sheet);
    return kind == KIND_SHEET ? save_sheet(&sheet) : save_art(&sheet.frame[0]);
}

/* ---- by the name --------------------------------------------------------------- */

const char *pic_load(Doc *d, const char *path)
{
    int kind = file_kind(path);
    unsigned char *data;
    const char *e;
    long n = 0;
    memset(d, 0, sizeof *d);
    if (kind < 0)
        return "Paint opens .DPP, .PCX and .BMP pictures,\nand HERO.SPR and SHEET.ANI.";
    if (kind == KIND_SPRITE || kind == KIND_SHEET)
        return old_load(d, kind);
    data = read_file(path, &n);
    if (!data)
        return "The file can't be read (or is too big to be a picture).";
    e = kind == KIND_PCX ? pcx_load(d, data, n) : kind == KIND_BMP ? bmp_load(d, data, n) : dpp_load(d, data, n);
    free(data);
    return e;
}

const char *pic_save(const Doc *d, const char *path)
{
    switch (file_kind(path)) {
    case KIND_DPP: return dpp_save(d, path);
    case KIND_PCX: return pcx_save(d, path);
    case KIND_BMP: return bmp_save(d, path);
    case KIND_SPRITE: return old_save(d, KIND_SPRITE);
    case KIND_SHEET: return old_save(d, KIND_SHEET);
    }
    return "Give the name an ending: .DPP (Paint's own), .PCX or .BMP.";
}

/* ---- a C header ---------------------------------------------------------------- */

/* The picture's name as C allows a name to be: small letters, digits
 * and _, not starting with a digit. "My-Cat.DPP" gives my_cat. */
static void c_name(const char *path, char *out, int max)
{
    const char *base = file_base(path);
    int n = 0;
    if (isdigit((unsigned char)base[0]))
        out[n++] = '_';
    for (; *base && *base != '.' && n < max - 1; base++)
        out[n++] = isalnum((unsigned char)*base) ? (char)tolower((unsigned char)*base) : '_';
    out[n] = 0;
    if (!n)
        strcpy(out, "picture");
}

const char *pic_export(const Doc *d, const char *path, char *made)
{
    static const char mark[] = "/* DOSDev Paint: ";
    char name[40], upper[40], header[300], line[80];
    const char *dot;
    unsigned char *old;
    char *text;
    long n = 0, len = 0, room;
    int i, f, x, y, kind = file_kind(path);
    const char *e;

    if (kind == KIND_SPRITE || kind == KIND_SHEET) {    /* the old kinds: ART.C's own headers */
        Sheet sheet;
        if ((e = old_rules(d, kind)) != NULL)
            return e;
        old_pack(d, &sheet);
        strcpy(made, kind == KIND_SHEET ? "SHEET.H" : "HERO.H");
        return kind == KIND_SHEET ? export_sheet(&sheet) : export_art(&sheet.frame[0]);
    }
    c_name(path, name, sizeof name);
    for (i = 0; name[i]; i++)
        upper[i] = (char)toupper((unsigned char)name[i]);
    upper[i] = 0;
    dot = strrchr(file_base(path), '.');
    snprintf(header, sizeof header, "%.*s.H", dot ? (int)(dot - path) : (int)strlen(path), path);
    strcpy(made, file_base(header));

    /* A header that Paint didn't write is never replaced. */
    old = read_file(header, &n);
    if (old) {
        int ours = n >= (long)sizeof mark - 1 && !memcmp(old, mark, sizeof mark - 1);
        free(old);
        if (!ours)
            return "A file of the header's name is there already, and isn't\none Paint made. It was left alone: move it away first.";
    }
    /* Room: at most 5 characters a pixel, and some for each row. */
    room = (long)d->w * d->h * d->frames * 5 + (long)d->h * d->frames * 16 + d->colours * 24L + 2048;
    text = malloc((size_t)room);
    if (!text)
        return "There isn't enough memory to write the header.";
    len += sprintf(text + len, "%s%s */\r\n#ifndef %s_PIC_H\r\n#define %s_PIC_H\r\n", mark, file_base(path), upper, upper);
    len += sprintf(text + len, "enum { %s_w = %d, %s_h = %d, %s_frames = %d, %s_ms = %d };\r\n",
                   name, d->w, name, d->h, name, d->frames, name, d->ms);
    len += sprintf(text + len, "static const unsigned char %s_rgb[%d][3] = {\r\n", name, d->colours);
    for (i = 0; i < d->colours; i++)
        len += sprintf(text + len, "    {%3d,%3d,%3d},\r\n", d->rgb[i][0], d->rgb[i][1], d->rgb[i][2]);
    if (d->frames > 1)
        snprintf(line, sizeof line, "%s[%d][%d][%d]", name, d->frames, d->h, d->w);
    else
        snprintf(line, sizeof line, "%s[%d][%d]", name, d->h, d->w);
    len += sprintf(text + len, "};\r\nstatic const unsigned char %s = {\r\n", line);
    for (f = 0; f < d->frames; f++) {
        if (d->frames > 1)
            len += sprintf(text + len, "  {\r\n");
        for (y = 0; y < d->h; y++) {
            len += sprintf(text + len, "    {");
            for (x = 0; x < d->w; x++)
                len += sprintf(text + len, "%d%s", d->frame[f][y * d->w + x], x == d->w - 1 ? "" : ",");
            len += sprintf(text + len, "},\r\n");
        }
        if (d->frames > 1)
            len += sprintf(text + len, "  },\r\n");
    }
    len += sprintf(text + len, "};\r\n#endif\r\n");
    e = write_file(header, (unsigned char *)text, len, NULL, 0);
    free(text);
    return e;
}
