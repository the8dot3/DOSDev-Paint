/* Exercise Paint's real layout, drawing and commands on host framebuffers. */
#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <string.h>
typedef struct { struct { unsigned ax,bx,cx,dx,es,bp; } x; struct { int bh; } h; } __dpmi_regs;
#define __dpmi_int(i,r) ((void)0)
#define __dpmi_yield() ((void)0)
#define dosmemget(addr,n,target) memset(target,255,n)
#define DP_TEST
#define main paint_main
#include "../MAIN.C"
#undef main

static unsigned char vga[320*200];
static unsigned vesa[640*480], palette[256];
static int available;
unsigned char *gfx_pixels8=vga;
unsigned *gfx_pixels32=vesa;
int gfx_open(int w,int h,int d)
{
    if (d==32) {assert(w==640 && h==480); return available;}
    assert(w==320 && h==200 && d==8);
    return 1;
}
void gfx_palette(int i,int r,int g,int b) {palette[i]=(r<<16)|(g<<8)|b;}
void gfx_close(void) {}
void gfx_show(void) {}
int gfx_pressed(void) {return 0;}
unsigned long gfx_ms(void) {return 0;}
const char *gfx_error(void) {return "error";}

int main(void)
{
    const char *sizes[]={"80x43","80x50","80x60","132x25","132x43","132x50","132x60"};
    unsigned original[16];
    char s[97];
    int i,j;
    for (i=0;i<7;i++) assert(large_screen(sizes[i]));
    assert(!large_screen(NULL) && !large_screen("") && !large_screen("80x25") && !large_screen("132x51"));
    unsetenv("DOSDEV_PALETTE");
    assert(display(1) && !big && palette[DESK]==borland[1]);
    memcpy(original,palette,sizeof original);
    for (i=0;i<16;i++) sprintf(s+i*6,"%06x",0xabc000+i);
    s[95]='G';
    assert(!theme_palette(s,colours+INK) && !memcmp(colours+INK,borland,sizeof borland));
    s[95]='F';
    setenv("DOSDEV_PALETTE",s,1);
    setenv("DOSDEV_THEME","test",1);
    assert(display(0) && palette[DESK]==0xabc001 && palette[TEXT]==0xabc00f);
    assert(!memcmp(original,palette,sizeof original));
    available=host=1;
    for (i=0;i<2;i++) {
        assert(big==i && !strcmp(theme,"test"));
        for (j=0;j<2;j++) {
            sheets=j;
            panel();
            command(GFX_F1); panel(); command(GFX_ESC);
            command(GFX_F10); panel(); command(GFX_RIGHT); panel();
            assert(click(menu_left()+15,ui.bar+6,1,1)=='U');
            click(ui.cx,ui.cy,1,0);
            assert(!changed());
            click(ui.cx,ui.cy,1,1);
            click(ui.cx+ui.cell,ui.cy,1,0);
            assert(art.pixel[0]==ink && art.pixel[1]==ink);
            panel();
            assert(big ? vesa[(ui.cy+4)*ui.w+ui.cx+4]==original[ink]
                       : vga[(ui.cy+4)*ui.w+ui.cx+4]==ink);
            assert(!command(GFX_EXIT) && pending);
            command(GFX_ESC);
            command('U');
            assert(!changed() && !pending);
            command('Z');
            if (sheets) {command('A'); panel(); command(GFX_ESC); assert(!playing);}
        }
        command('M');
    }
    assert(!big && command(GFX_EXIT) && exit_code==100);
    assert(command(TO_DOS) && exit_code==0);
    puts("Paint display and input checks passed");
    return 0;
}
