/* DOSDev Paint - single sprite or four frames. All measurements here are in
 * screen pixels except x and y, which address the sixteen by sixteen art. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#ifndef DP_TEST
#include <dpmi.h>
#include <sys/movedata.h>
#endif
#include "DISPLAY.H"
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
static int nu, nr, x, y, ink = 9, grid = 1, pending;
static int mouse, mx, my, buttons, pointer, dragging;
static const char *status;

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

/* Pixels are palette indices in VGA and RGB in VESA. Text comes from
 * the machine's own 8x8 or 8x16 font, as it does in the text tools. */
static Layout ui;
static unsigned colours[CHECK2+1];
static unsigned char font[256*16];
static int big, zoom_out, host, exit_code, help, menu=-1, choice;
static const char *theme;

static int display(int want)
{
    int i, ok=want && gfx_open(640,480,32);
    __dpmi_regs r={0};
    if (!ok && !gfx_open(320,200,8)) return 0;
    big=ok;
    ui=layout(big,zoom_out);
    for (i=0;i<16;i++)
        colours[i]=(rgb[i][0]<<16)|(rgb[i][1]<<8)|rgb[i][2];
    theme=getenv("DOSDEV_THEME");
    if (!theme_palette(getenv("DOSDEV_PALETTE"),colours+INK)) theme="borland";
    if (!theme || !*theme) theme="custom";
    colours[CHECK1]=blend(colours[DESK],colours[TEXT],1);
    colours[CHECK2]=blend(colours[DESK],colours[TEXT],2);
    if (!big) for (i=0;i<=CHECK2;i++)
        gfx_palette(i,colours[i]>>16,(colours[i]>>8)&255,colours[i]&255);
    r.x.ax=0x1130;
    r.h.bh=big ? 6 : 3;
    __dpmi_int(0x10,&r);
    dosmemget((unsigned long)r.x.es*16+r.x.bp,128*ui.font,font);
    memset(&r,0,sizeof r);
    __dpmi_int(0x33,&r);
    mouse=r.x.ax==0xffff;
    if (mouse) {
        r.x.ax=7; r.x.cx=0; r.x.dx=639;
        __dpmi_int(0x33,&r);
        r.x.ax=8; r.x.cx=0; r.x.dx=ui.h-1;
        __dpmi_int(0x33,&r);
    }
    pointer=buttons=dragging=0;
    mx=ui.w/2; my=ui.h/2;
    if (want && !big) status="VESA unavailable. Using VGA.";
    return 1;
}

static void box(int a,int b,int w,int h,int c)
{
    int i;
    if (a<0 || b<0 || a+w>ui.w || b+h>ui.h || w<=0 || h<=0) return;
    if (!big) {
        while (h-- > 0) memset(gfx_pixels8 + ui.w*b++ + a,c,w);
    } else while (h-- > 0) {
        unsigned *p=gfx_pixels32 + ui.w*b++ + a;
        for (i=0;i<w;i++) p[i]=colours[c];
    }
}

static void outline(int a,int b,int w,int h,int c)
{
    box(a,b,w,1,c); box(a,b+h-1,w,1,c);
    box(a,b,1,h,c); box(a+w-1,b,1,h,c);
}

static void label(int a,int b,const char *s,int c)
{
    int i,j;
    for (;*s && a+8<=ui.w;s++,a+=8) {
        int ch=(unsigned char)*s;
        if (ch<32 || ch>126) ch='?';
        for (j=0;j<ui.font;j++) {
            int bits=font[ch*ui.font+j];
            for (i=0;i<8;i++) if (bits&(128>>i)) box(a+i,b+j,1,1,c);
        }
    }
}

static void centre(int a,int w,int b,const char *s,int c)
{
    label(a+(w-8*(int)strlen(s))/2,b,s,c);
}

typedef struct { const char *name; int key; } Action;
static const Action tools[]={
    {"Draw",GFX_SPACE},{"Erase",'X'},{"Fill",'F'},{"Pick",'P'},
    {"Undo",'U'},{"Redo",'R'},{"Flip X",'H'},{"Flip Y",'V'},
    {"Turn",'T'},{"Grid",'G'},{"Zoom",'Z'},{"Ink",'C'},
    {"Save",'S'},{"Export",'E'}
};
static const char *menus[]={"File","Edit","View","Frames","Help"};
static int menu_x(int item)
{
    static const int positions[]={4,52,100,148,212};
    return positions[item==4 && !sheets ? 3 : item];
}
enum { TO_DOS=400 };
static const Action actions[][8]={
    {{"Save          F2",'S'},{"Save + export  E",'E'},{"Exit       Alt-X",GFX_EXIT},{"Exit to DOS",TO_DOS}},
    {{"Undo           U",'U'},{"Redo           R",'R'},{"Flip across    H",'H'},{"Flip down      V",'V'},{"Turn right     T",'T'},{"Fill           F",'F'},{"Pick ink       P",'P'}},
    {{"Grid           G",'G'},{"Zoom           Z",'Z'},{"Screen size    M",'M'}},
    {{"Previous       B",'B'},{"Next           N",'N'},{"Copy to next   D",'D'},{"Play           A",'A'}},
    {{"Keys          F1",GFX_F1}}
};

static int menu_count(void)
{
    int n=0;
    while (actions[menu][n].key && (host || actions[menu][n].key!=TO_DOS)) n++;
    return n;
}
static int menu_left(void)
{
    return menu_x(menu)+152>ui.w ? ui.w-152 : menu_x(menu);
}

static void overlay(void)
{
    int i, pad=(ui.bar-ui.font)/2;
    for (i=0;i<5;i++) {
        int a=menu_x(i);
        if (!sheets && i==3) continue;
        if (i==menu) box(a,0,8*strlen(menus[i])+8,ui.bar,SELECTED);
        label(a+4,pad,menus[i],INK);
        box(a+4+(i==3 ? 8 : 0),pad+ui.font,7,1,HOT);
    }
    if (menu>=0) {
        int left=menu_left(), n=menu_count();
        box(left,ui.bar,152,n*ui.bar+8,BAR);
        outline(left+1,ui.bar+1,150,n*ui.bar+6,INK);
        for (i=0;i<n;i++) {
            int b=ui.bar*(i+1)+4;
            if (i==choice) box(left+3,b,146,ui.bar,SELECTED);
            label(left+12,b+pad,host && actions[menu][i].key==GFX_EXIT ?
                  "DOSDev     Alt-X" : actions[menu][i].name,INK);
        }
    } else if (help) {
        const char *rows[]={
            "Arrows move    Space draws",
            "Left draws     Right erases",
            "0 transparent  C cycles ink",
            "F2 saves       E also exports",
            "F10 menus      M screen size",
            sheets ? "B/N frame  D copy  A play" : "G grid         Z zoom",
            "Esc closes this window"
        };
        char buf[40];
        int a=(ui.w-264)/2, b=(ui.h-10*ui.bar)/2;
        box(a,b,264,10*ui.bar,DIALOG);
        outline(a+3,b+3,258,10*ui.bar-6,INK);
        snprintf(buf,sizeof buf,"DP  %dx%d  %.12s",ui.w,ui.h,theme);
        centre(a,264,b+ui.bar,buf,INK);
        for (i=0;i<7;i++) label(a+16,b+(2+i)*ui.bar,rows[i],INK);
    }
}

static void panel(void)
{
    int i,j, pad=(ui.bar-ui.font)/2, a=ui.side, w=ui.w-10-a;
    int shown=playing ? (int)((current.index+(gfx_ms()-started)/150)%FRAMES) : current.index;
    const Sprite *image=&current.sheet.frame[shown];
    int bottom=ui.palette-(big ? 12 : 5), top=ui.bar+ui.font/2+2;
    char info[80];
    box(0,0,ui.w,ui.h,DESK);
    box(0,0,ui.w,ui.bar,BAR);
    label(ui.w-(big ? 112 : 24),pad,big ? "DOSDev Paint" : "DP",INK);
    outline(4,top,ui.w-8,bottom-top,TEXT);
    outline(6,top+2,ui.w-12,bottom-top-4,TEXT);
    box(a-6,top,1,bottom-top,TEXT);
    snprintf(info,sizeof info," %s%s ",sheets ? "SHEET.ANI" : "HERO.SPR",changed() ? "*" : "");
    box(16,top-ui.font/2,strlen(info)*8,ui.font,DESK);
    label(16,top-ui.font/2,info,TEXT);
    snprintf(info,sizeof info," X%02d Y%02d  Ink %02d ",x,y,ink);
    box(a+6,top-ui.font/2,strlen(info)*8,ui.font,DESK);
    label(a+6,top-ui.font/2,info,ACCENT);
    for (j=0;j<16;j++) for (i=0;i<16;i++) {
        int c=image->pixel[j*16+i], l=ui.cx+i*ui.cell, t=ui.cy+j*ui.cell;
        box(l,t,ui.cell-grid,ui.cell-grid,c ? c : CHECK1+(i+j)%2);
        if (!playing && x==i && y==j) {
            outline(l,t,ui.cell,ui.cell,0);
            outline(l+1,t+1,ui.cell-2,ui.cell-2,9);
        }
    }
    for (i=0;i<(sheets ? FRAMES : 1);i++) {
        int left=frame_left(ui,i,sheets), size=sheets ? ui.thumb : 16;
        int f=sheets ? i : shown, z=size/16;
        outline(left-2,ui.thumb_y-2,size+4,size+4,shown==f ? KEY : ACCENT);
        for (j=0;j<256;j++) {
            int c=current.sheet.frame[f].pixel[j];
            box(left+j%16*z,ui.thumb_y+j/16*z,z,z,c ? c : CHECK1+(j%16+j/16)%2);
        }
    }
    if (sheets) snprintf(info,sizeof info,"%d/4  B N  D  A %s",shown+1,playing ? "Stop" : "Play");
    else strcpy(info,"16 x 16");
    centre(a,w,ui.thumb_y+(sheets ? ui.thumb : 16)+6,info,ACCENT);
    if (big) {
        box(a+6,ui.tools-15,w-12,1,ACCENT);
        centre(a,w,ui.tools+7*ui.step+10,"0 Transparent   M Screen",ACCENT);
    }
    for (i=0;i<14;i++) {
        int l=a+(i%2)*(w/2)+(big ? 16 : 2), t=ui.tools+i/2*ui.step;
        char key[2]={(char)tools[i].key,0};
        label(l,t,i==0 ? (big ? "Space" : "Sp") : key,KEY);
        label(l+(big ? 48 : 22),t,tools[i].name,TEXT);
    }
    for (i=0;i<16;i++) {
        int left=i*ui.w/16, cw=ui.w/16;
        if (i==ink) outline(left,ui.palette,cw,ui.swatch,KEY);
        box(left+2,ui.palette+2,cw-4,ui.swatch-4,i);
        if (!i) centre(left,cw,ui.palette+(ui.swatch-ui.font)/2,"/",9);
    }
    box(0,ui.h-ui.bar,ui.w,ui.bar,pending ? DIALOG : BAR);
    label(4,ui.h-ui.bar+pad,pending ? "Unsaved. Q discards, Esc cancels." :
          status ? status : big ? "Space Draw   X Erase   E Export" :
          "F1 Help   F10 Menu   M Size   Esc Exit",INK);
    if (big && !pending) label(ui.w-272,ui.h-ui.bar+pad,"F1 Help   F10 Menu   Alt-X Exit",INK);
    overlay();
    if (pointer) {
        for (i=0;i<7*(big+1);i++) for (j=0;j<=i/2;j++)
            box(mx+j,my+i,1,1,j==0 || j==i/2 ? 0 : 9);
    }
    gfx_show();
}

static int click(int px,int py,int down,int first)
{
    static int stroke;
    int i, w=ui.w-10-ui.side;
    /* A click on a menu or swatch must never start a brush stroke. */
    if (first) stroke=0;
    else if (!stroke) return 0;
    if (pending) return 0;
    if (help) { if (first) help=0; return 0; }
    if (playing) return first ? 'A' : 0;
    if (py<ui.bar && first) {
        for (i=0;i<5;i++)
            if ((sheets || i!=3) && px>=menu_x(i) && px<menu_x(i)+8*(int)strlen(menus[i])+8) {
                menu=menu==i ? -1 : i;
                choice=0;
                return 0;
            }
        menu=-1;
        return 0;
    }
    if (menu>=0) {
        int k=0;
        if (!first) return 0;
        if (px>=menu_left() && px<menu_left()+152 && py>=ui.bar+4) {
            i=(py-ui.bar-4)/ui.bar;
            if (i<menu_count()) k=actions[menu][i].key;
        }
        menu=-1;
        return k;
    }
    if (sheets && first && py>=ui.thumb_y && py<ui.thumb_y+ui.thumb)
        for (i=0;i<FRAMES;i++) {
            int l=frame_left(ui,i,1);
            if (px>=l && px<l+ui.thumb) current.index=i;
        }
    if (first && px>=ui.side && px<ui.side+w && py>=ui.tools && py<ui.tools+7*ui.step)
        return tools[2*((py-ui.tools)/ui.step)+(px>=ui.side+w/2)].key;
    if (first && py>=ui.palette && py<ui.palette+ui.swatch) ink=px/(ui.w/16);
    if (px>=ui.cx && px<ui.cx+16*ui.cell && py>=ui.cy && py<ui.cy+16*ui.cell) {
        int colour=down&2 ? 0 : ink;
        stroke=1;
        x=(px-ui.cx)/ui.cell; y=(py-ui.cy)/ui.cell;
        if (art.pixel[y*16+x]!=colour) {
            paint(colour,0);
            dragging=1;
        }
    }
    return 0;
}

static int poll_mouse(void)
{
    __dpmi_regs r={0};
    int prev=buttons, px,py;
    if (!mouse) return 0;
    r.x.ax=3;
    __dpmi_int(0x33,&r);
    px=r.x.cx/(big ? 1 : 2);
    py=r.x.dx;
    if (px>=ui.w) px=ui.w-1;
    if (py>=ui.h) py=ui.h-1;
    if (mx!=px || my!=py) pointer=1;
    mx=px; my=py; buttons=r.x.bx&3;
    if (!buttons || buttons!=prev) dragging=0;
    return buttons ? click(mx,my,buttons,!prev) : 0;
}

static int command(int k)
{
    const char *error;
    pointer=dragging=0;
    if (pending) {
        pending=0;
        return k=='Q';
    }
    if (help) { help=0; return 0; }
    if (menu>=0) {
        if (k=='F' || k=='E' || k=='V' || k=='H' || (sheets && k=='R')) {
            menu=k=='F' ? 0 : k=='E' ? 1 : k=='V' ? 2 : k=='R' ? 3 : 4;
            choice=0;
        } else if (k==GFX_ESC || k==GFX_F10) menu=-1;
        else if (k==GFX_LEFT || k==GFX_RIGHT) {
            do menu=(menu+(k==GFX_LEFT ? 4 : 1))%5; while (!sheets && menu==3);
            choice=0;
        } else if (k==GFX_DOWN || k==GFX_UP)
            choice=(choice+(k==GFX_DOWN ? 1 : menu_count()-1))%menu_count();
        else if (k==GFX_ENTER) {
            k=actions[menu][choice].key;
            menu=-1;
            return command(k);
        }
        return 0;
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
    case GFX_F10: menu=choice=0; break;
    case GFX_F1: help=1; break;
    case 'M':
        status="320x200 VGA. M requests VESA.";
        if (!display(!big)) { exit_code=1; return 1; }
        if (big) status="640x480 VESA. M switches to VGA.";
        break;
    case GFX_EXIT: case TO_DOS: case GFX_ESC:
        exit_code=host && k!=TO_DOS ? 100 : 0;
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
    case 'Z': zoom_out=!zoom_out; ui=layout(big,zoom_out); break;
    case 'G': grid=!grid; break;
    case 'U': if (nu) { push(redo,&nr); current=undo[--nu]; status="Undone. R redoes."; } break;
    case 'R': if (nr) { push(undo,&nu); current=redo[--nr]; status="Redone. U undoes."; } break;
    case GFX_F2: case 'S': case 'E':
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
    int k, batch;
    const char *back=getenv("DOSDEV_BACK");
    host=back && !strcmp(back,"1");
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
    if (!display(large_screen(getenv("DOSDEV_SCREEN")))) {puts(gfx_error());return 1;}
    panel();
    for (;;) {
        int ox=mx, oy=my, prev=buttons;
        k=poll_mouse();
        if (!k) k=gfx_pressed();
        if (k && command(k)) break;
        if (k || playing || ox!=mx || oy!=my || prev!=buttons) panel();
        else __dpmi_yield();
    }
    gfx_close();
    if (exit_code==1) puts(gfx_error());
    return exit_code;
}
