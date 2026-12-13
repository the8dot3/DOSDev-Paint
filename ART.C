/* DOSDev Paint. The file layer is portable C, independent of VGA and DOS. */
#include "ART.H"
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#ifndef O_BINARY
#define O_BINARY 0
#endif

Sprite transform(Sprite art, enum Transform action)
{
    Sprite result;
    int x, y;
    for (y=0; y<SIDE; y++) {
        for (x=0; x<SIDE; x++) {
            int dx = x, dy = y;
            if (action == FLIP_HORIZONTAL) dx = SIDE-1-x;
            if (action == FLIP_VERTICAL) dy = SIDE-1-y;
            if (action == ROTATE_RIGHT) {
                dx = SIDE-1-y;
                dy = x;
            }
            result.pixel[dy*SIDE+dx] = art.pixel[y*SIDE+x];
        }
    }
    return result;
}

const unsigned char rgb[16][3] = {
    {0,0,0}, {24,24,46}, {53,48,90}, {96,76,138},
    {166,113,207}, {244,156,202}, {232,72,87}, {255,142,69},
    {255,219,108}, {255,247,226}, {123,225,230}, {44,165,204},
    {52,94,167}, {42,118,102}, {100,194,116}, {198,236,132}
};

static unsigned checksum(const unsigned char *p, int n)
{
    unsigned a = 0, b = 0;
    while (n--) {
        a = (a + *p++) % 255;
        b = (b + a) % 255;
    }
    return a + 256 * b;
}

#define CAP 4096
/* -1 means missing, -2 means unreadable or larger than the format allows. */
static int read_all(const char *path, unsigned char *data)
{
    FILE *f = fopen(path, "rb");
    int n;
    if (!f) return errno == ENOENT ? -1 : -2;
    n = (int)fread(data, 1, CAP, f);
    if (ferror(f) || n == CAP) n = -2;
    if (fclose(f)) return -2;
    return n;
}

static int decode(const unsigned char *data, int n, Sprite *s)
{
    int i;
    if (n != 266 || memcmp(data, "DPSP\001\020\020\000", 8)) return 0;
    if (checksum(data,264) != data[264] + 256u * data[265]) return 0;
    for (i = 8; i < 264; i++) if (data[i] > 15) return 0;
    memcpy(s->pixel, data + 8, 256);
    return 1;
}

const char *load_art(Sprite *s)
{
    unsigned char data[CAP];
    int n = read_all("HERO.SPR",data);
    if (n == -1) return "No HERO.SPR";
    return decode(data,n,s) ? NULL : "Cannot read HERO.SPR";
}

/* DOS rename cannot replace a file. Keep the old bytes until the swap
 * succeeds. Never take over an unknown temporary or backup file. */
static const char *replace(const char *path, const char *tmp, const char *bak,
                           const unsigned char *data, int n, int exists)
{
    unsigned char check[CAP];
    int fd, ok;
    struct stat st;
    if (!stat(bak,&st) || errno != ENOENT) return "Check backup before saving";
    fd = open(tmp,O_WRONLY|O_BINARY|O_CREAT|O_EXCL,0666);
    if (fd < 0) return "Cannot create temp file";
    ok = write(fd,data,n) == n;
    if (close(fd) || !ok || read_all(tmp,check) != n || memcmp(check,data,n)) {
        remove(tmp);
        return "Write failed. Original kept";
    }
    if (exists && rename(path,bak)) {
        remove(tmp);
        return "Cannot move original";
    }
    if (rename(tmp,path)) {
        if (exists && rename(bak,path)) return "Recover backup and temp";
        remove(tmp);
        return "Save failed. Original kept";
    }
    if (exists) remove(bak);
    return NULL;
}

const char *save_art(const Sprite *s)
{
    unsigned char old[CAP], data[266] = "DPSP\001\020\020\000";
    Sprite previous;
    unsigned sum;
    int n = read_all("HERO.SPR",old);
    if (n != -1 && !decode(old,n,&previous)) return "Unknown HERO.SPR kept";
    memcpy(data + 8,s->pixel,256);
    sum = checksum(data,264);
    data[264] = sum & 255;
    data[265] = sum >> 8;
    if (!decode(data,266,&previous)) return "Bad colour index";
    return replace("HERO.SPR","HERO.STM","HERO.SBK",data,266,n != -1);
}

static const char mark[] = "/* DOSDev Paint: HERO.SPR */\r\n";
const char *export_art(const Sprite *s)
{
    unsigned char old[CAP];
    char text[CAP], tail[32];
    int i, len, n = read_all("HERO.H",old);
    if (n != -1) {
        if (n < (int)sizeof mark + 12 || memcmp(old,mark,sizeof mark-1))
            return "Unknown HERO.H kept";
        /* The final 12 bytes hold the checksum of all preceding bytes. */
        sprintf(tail,"/* %04X */\r\n",checksum(old,n-12));
        if (memcmp(old+n-12,tail,12)) return "Edited HERO.H kept";
    }
    len = sprintf(text,"%s#ifndef HERO_H\r\n#define HERO_H\r\n"
        "static const unsigned char hero_rgb[16][3] = {\r\n",mark);
    for (i=0;i<16;i++)
        len += sprintf(text+len,"    {%3d,%3d,%3d},\r\n",rgb[i][0],rgb[i][1],rgb[i][2]);
    len += sprintf(text+len,"};\r\nstatic const unsigned char hero[16][16] = {\r\n");
    for (i=0;i<256;i++) {
        if (s->pixel[i]>15) return "Bad colour index";
        if (i%16==0) len += sprintf(text+len,"    {");
        len += sprintf(text+len,"%2d%s",s->pixel[i],i%16==15 ? "},\r\n" : ",");
    }
    len += sprintf(text+len,"};\r\n#endif\r\n");
    len += sprintf(text+len,"/* %04X */\r\n",checksum((unsigned char *)text,len));
    return replace("HERO.H","HERO.HTM","HERO.HBK",(unsigned char *)text,len,n != -1);
}
