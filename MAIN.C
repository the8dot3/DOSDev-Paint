/* DOSDev Paint - single sprite or four frames. All measurements here are in
 * screen pixels except x and y, which address the sixteen by sixteen art. */
#include <stdio.h>
#include <string.h>
#include <dpmi.h>
#include "GFX.H"
#include "ART.H"

#define HISTORY 32
typedef struct { Sheet sheet; int index; } State;
static State current, undo[HISTORY], redo[HISTORY];
static Sheet saved;
static int sheets, playing;
static unsigned long started;
#define art (current.sheet.frame[current.index])

static int changed(void)
{
    return memcmp(&current.sheet,&saved,sizeof saved)!=0;
}
static int nu, nr, x, y, ink = 9, grid = 1, cell = 9, pending;
static int mouse, mx, my, buttons, pointer, dragging;
static const char *status = "Arrows move. Space paints. C colours.";

static void push(State *stack, int *n)
{
    if (*n == HISTORY) {
        memmove(stack,stack+1,(HISTORY-1)*sizeof *stack);
        --*n;
    }
    stack[(*n)++] = current;
}

static void paint(int colour, int fill)
{
    int queue[256], head = 0, tail = 0, pos = y*16+x;
    int old = art.pixel[pos];
    if (old == colour) return;
    if (!dragging) push(undo,&nu);
    nr = 0;
    status="U undoes. E saves and exports.";
    art.pixel[pos] = colour;
    if (!fill) return;
    /* Mark on insertion. Each pixel can enter the queue only once. */
    queue[tail++] = pos;
    while (head < tail) {
        int p = queue[head++], i;
        int near[4] = {p-16, p+16, p%16 ? p-1 : -1, p%16==15 ? -1 : p+1};
        for (i=0;i<4;i++) {
            int q = near[i];
            if (q>=0 && q<256 && art.pixel[q]==old) {
                art.pixel[q] = colour;
                queue[tail++] = q;
            }
        }
    }
}

static void change_shape(enum Transform action)
{
    Sprite next = transform(art, action);
    if (!memcmp(&next,&art,sizeof art)) {
        status="Same picture. History unchanged.";
        return;
    }
    push(undo,&nu);
    nr=0;
    art=next;
    status=action==ROTATE_RIGHT ? "Turned clockwise. U undoes." :
           action==FLIP_HORIZONTAL ? "Flipped left to right. U undoes." :
           "Flipped top to bottom. U undoes.";
}

static void box(int a,int b,int w,int h,int c)
{
    while (h-- > 0) memset(gfx_pixels8 + 320*b++ + a,c,w);
}

static void panel(void)
{
    int i, j;
    char info[40];
    int shown=playing ? (int)((current.index+(gfx_ms()-started)/150)%FRAMES) : current.index;
    const Sprite *image=&current.sheet.frame[shown];
    memset(gfx_pixels8,1,64000);
    box(0,0,320,13,12);
    if (sheets) {
        sprintf(info,"DP  %d/4  %s",shown+1,playing ? "A Stop" : "A Play  D Copy");
        gfx_text(6,2,info,9);
        gfx_text(232,2,changed() ? "SHEET.ANI*" : "SHEET.ANI",9);
    } else {
        gfx_text(6,2,"DP  DOSDev Paint",9);
        gfx_text(239,2,changed() ? "HERO.SPR*" : "HERO.SPR",9);
    }
    box(9,17,146,146,2);
    if (sheets) {
        int f;
        for (f=0;f<FRAMES;f++) {
            int left=230+22*f;
            box(left,30,20,20,shown==f ? 8 : 2);
            for (j=0;j<16;j++) for (i=0;i<16;i++) {
                int c=current.sheet.frame[f].pixel[j*16+i];
                box(left+2+i,32+j,1,1,c ? c : 16+(i+j)%2);
            }
        }
    } else box(268,30,20,20,12);
    for (j=0;j<16;j++) for (i=0;i<16;i++) {
        int c = image->pixel[j*16+i];
        int a=10+i*cell, b=18+j*cell;
        if (!c) c = (i+j)%2 ? 16 : 17;
        box(a,b,cell-grid,cell-grid,c);
        if (!sheets) box(270+i,32+j,1,1,c);
        if (!playing && x==i && y==j) {
            int border = c==9 ? 1 : 9;
            box(a,b,cell,1,border); box(a,b+cell-1,cell,1,border);
            box(a,b,1,cell,border); box(a+cell-1,b,1,cell,border);
        }
    }
    gfx_text(166,20,"16 x 16",10);
    gfx_text(236,20,sheets ? "B/N Frame" : "Actual",10);
    sprintf(info,"X%02d Y%02d",x,y);
    gfx_text(166,34,info,9);
    sprintf(info,"Ink %02d",ink);
    gfx_text(166,46,info,9);
    box(218,45,10,10,ink);
    gfx_text(166,64,"Space Draw  X Erase",9);
    gfx_text(166,77,"F Fill      P Pick",9);
    gfx_text(166,90,"U Undo      R Redo",9);
    gfx_text(166,103,"G Grid      Z Zoom",9);
    gfx_text(166,116,"H Flip X   V Flip Y",9);
    gfx_text(166,129,"T Turn 90  Esc Exit",9);
    gfx_text(166,141,"S Save     E Export",8);
    gfx_text(166,154,"0 = transparent",10);
    for (i=0;i<16;i++) {
        int left=9+i*19;
        box(left,167,18,14,i==ink ? 9 : 2);
        box(left+2,169,14,10,i);
        if (!i) gfx_text(left+5,170,"/",9);
    }
    box(0,186,320,14,2);
    gfx_text(5,189,pending ? "Unsaved. Q discards, Esc cancels." : status,9);
    if (pointer) {
        for (i=0;i<7 && my+i<200;i++)
            for (j=0;j<=i/2 && mx+j<320;j++)
                box(mx+j,my+i,1,1,j==0 || j==i/2 ? 1 : 9);
    }
    gfx_show();
}

static void poll_mouse(void)
{
    __dpmi_regs r;
    int prev=buttons;
    if (!mouse) return;
    memset(&r,0,sizeof r);
    r.x.ax=3;
    __dpmi_int(0x33,&r);
    if (mx!=r.x.cx/2 || my!=r.x.dx) pointer=1;
    mx=r.x.cx/2; my=r.x.dx; buttons=r.x.bx&3;
    if (!buttons || buttons!=prev) dragging=0;
    if (pending || playing || !buttons) return;
    if (sheets && !prev && mx>=230 && mx<318 && my>=30 && my<50)
        current.index=(mx-230)/22;
    if (mx>=9 && mx<313 && my>=167 && my<181) ink=(mx-9)/19;
    if (mx>=10 && mx<10+16*cell && my>=18 && my<18+16*cell) {
        int colour=buttons&2 ? 0 : ink;
        x=(mx-10)/cell; y=(my-18)/cell;
        if (art.pixel[y*16+x]!=colour) {
            paint(colour,0);
            dragging=1;
        }
    }
}

static int command(int k)
{
    const char *error;
    pointer=dragging=0;
    if (pending) {
        pending=0;
        return k=='Q';
    }
    if (playing) {
        if (k==GFX_ESC || k=='A') {
            playing=0;
            status="B/N frame. D copies to next. A plays.";
        }
        return 0;
    }
    if (sheets) {
        int next=(current.index+1)%FRAMES;
        if (k=='A') {
            started=gfx_ms();
            playing=1;
            status="Preview only. A or Esc stops.";
            return 0;
        }
        if (k=='B' || k=='N') {
            current.index=k=='N' ? next : (current.index+FRAMES-1)%FRAMES;
            return 0;
        }
        if (k=='D') {
            if (memcmp(&art,&current.sheet.frame[next],sizeof art)) {
                push(undo,&nu);
                nr=0;
                current.sheet.frame[next]=art;
                status="Copied to next frame. U undoes.";
            } else status="Same pose. History unchanged.";
            current.index=next;
            return 0;
        }
    }
    switch (k) {
    case GFX_ESC:
        if (!changed()) return 1;
        pending=1; break;
    case GFX_LEFT: if (x>0) --x; break;
    case GFX_RIGHT: if (x<15) ++x; break;
    case GFX_UP: if (y>0) --y; break;
    case GFX_DOWN: if (y<15) ++y; break;
    case GFX_SPACE: paint(ink,0); break;
    case 'X': paint(0,0); break;
    case 'C': ink=(ink+1)%16; break;
    case 'P': ink=art.pixel[y*16+x]; break;
    case 'H': change_shape(FLIP_HORIZONTAL); break;
    case 'V': change_shape(FLIP_VERTICAL); break;
    case 'T': change_shape(ROTATE_RIGHT); break;
    case 'F': paint(ink,1); break;
    case 'Z': cell=cell==9 ? 6 : 9; break;
    case 'G': grid=!grid; break;
    case 'U': if (nu) { push(redo,&nr); current=undo[--nu]; status="Undone. R redoes."; } break;
    case 'R': if (nr) { push(undo,&nu); current=redo[--nr]; status="Redone. U undoes."; } break;
    case 'S': case 'E':
        error=sheets ? save_sheet(&current.sheet) : save_art(&art);
        if (error) {status=error; break;}
        saved=current.sheet;
        status=sheets ? "Saved SHEET.ANI. E exports SHEET.H." : "Saved HERO.SPR. E exports HERO.H.";
        if (k=='E') {
            error=sheets ? export_sheet(&current.sheet) : export_art(&art);
            status=error ? error : "Saved and exported. Build to see it.";
        }
        break;
    default: if (k>='0' && k<='9') ink=k-'0';
    }
    return 0;
}

int main(int argc,char **argv)
{
    const char *error;
    __dpmi_regs r;
    int i, k, batch;
    sheets=argc>1 && !strcmp(argv[1],"/SHEET");
    batch=argc==2+sheets && !strcmp(argv[1+sheets],"/EXPORT");
    if (argc!=1+sheets && !batch) {
        puts("Run DP [/SHEET] [/EXPORT] in the project folder.");
        return 1;
    }
    error=sheets ? load_sheet(&current.sheet) : load_art(&art);
    if (batch) {
        if (!error) error=sheets ? export_sheet(&current.sheet) : export_art(&art);
        if (error) puts(error);
        return error!=NULL;
    }
    if (error && strcmp(error,sheets ? "No SHEET.ANI" : "No HERO.SPR")) {
        puts(error);
        return 1;
    }
    if (sheets) status="B/N frame. D copies to next. A plays.";
    saved=current.sheet;
    if (!gfx_open(320,200,8)) {puts(gfx_error());return 1;}
    for (i=0;i<16;i++) gfx_palette(i,rgb[i][0],rgb[i][1],rgb[i][2]);
    gfx_palette(16,54,61,88);
    gfx_palette(17,70,78,105);
    memset(&r,0,sizeof r);
    __dpmi_int(0x33,&r);
    mouse=r.x.ax==0xffff;
    for (;;) {
        poll_mouse();
        k=gfx_pressed();
        if (k && command(k)) break;
        panel();
    }
    gfx_close();
    return 0;
}
