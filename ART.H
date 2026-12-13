#ifndef ART_H
#define ART_H

#define SIDE 16
typedef struct { unsigned char pixel[SIDE * SIDE]; } Sprite;
enum Transform { FLIP_HORIZONTAL, FLIP_VERTICAL, ROTATE_RIGHT };
Sprite transform(Sprite art, enum Transform action);
extern const unsigned char rgb[16][3];
/* All files belong to the current project. Return NULL on success. */
const char *load_art(Sprite *s);
const char *save_art(const Sprite *s);
const char *export_art(const Sprite *s);
#define FRAMES 4
typedef struct { Sprite frame[FRAMES]; } Sheet;
const char *load_sheet(Sheet *s);
const char *save_sheet(const Sheet *s);
const char *export_sheet(const Sheet *s);
#endif
