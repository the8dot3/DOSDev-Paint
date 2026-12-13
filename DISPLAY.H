/* DP's display contract. Artwork always owns 0..15, even on a light desk. */
#ifndef DP_DISPLAY_H
#define DP_DISPLAY_H
#include <string.h>
enum { INK=16, DESK, SELECTED, DIALOG, HOT, BAR=23, ACCENT=27, KEY=30,
       TEXT, CHECK1, CHECK2 };
static const unsigned borland[16]={
    0,0x0000aa,0x00aa00,0x00aaaa,0xaa0000,0xaa00aa,0xaa5500,0xaaaaaa,
    0x555555,0x5555ff,0x55ff55,0x55ffff,0xff5555,0xff55ff,0xffff55,0xffffff
};

static int large_screen(const char *s)
{
    static const char *sizes[]={"80x43","80x50","80x60","132x25","132x43","132x50","132x60"};
    unsigned i;
    if (s) for (i=0;i<sizeof sizes/sizeof *sizes;i++)
        if (!strcmp(s,sizes[i])) return 1;
    return 0;
}

/* The host supplies the exact RGB values, including for future themes. */
static int theme_palette(const char *s, unsigned *out)
{
    unsigned tmp[16]={0};
    int i;
    memcpy(out,borland,sizeof borland);
    if (!s || strlen(s)!=96) return 0;
    for (i=0;i<96;i++) {
        int c=s[i], d;
        if (c>='0' && c<='9') d=c-'0';
        else if (c>='a' && c<='f') d=c-'a'+10;
        else if (c>='A' && c<='F') d=c-'A'+10;
        else return 0;
        tmp[i/6]=tmp[i/6]*16+d;
    }
    memcpy(out,tmp,sizeof tmp);
    return 1;
}

static unsigned blend(unsigned a,unsigned b,int weight)
{
    unsigned result=0;
    int shift;
    for (shift=0;shift<=16;shift+=8)
        result|=((((a>>shift)&255)*(8-weight)+((b>>shift)&255)*weight)/8)<<shift;
    return result;
}

typedef struct {
    int w,h,font,bar,cx,cy,cell,side,thumb,thumb_y,tools,step,palette,swatch;
} Layout;

static Layout layout(int big,int zoom_out)
{
    Layout l=big ? (Layout){640,480,16,24,16,44,21,372,32,62,151,28,402,44}
                 : (Layout){320,200,8,12,10,24,8,148,16,28,68,12,163,20};
    if (zoom_out) {
        int inset=big ? 56 : 16;
        l.cx+=inset;
        l.cy+=inset;
        l.cell-=inset/8;
    }
    return l;
}

static int frame_left(Layout l,int f,int sheet)
{
    int centre=(l.side+l.w-10)/2;
    return sheet ? centre+(f-2)*(l.thumb+12)+6 : centre-8;
}
#endif
