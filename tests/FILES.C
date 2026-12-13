#include "ART.H"
#include <assert.h>
#include <string.h>
#include <stdio.h>
int main(int argc, char **argv)
{
    Sprite s = {{0}}, t;
    int i;
    if (argc > 1 && !strcmp(argv[1],"export")) {
        if (load_art(&s)) return 1;
        if (export_art(&s)) return 1;
        return 0;
    }
    for (i=0;i<256;i++) s.pixel[i]=i%16;
    assert(!save_art(&s) && !load_art(&t));
    assert(!memcmp(&s,&t,sizeof s));
    assert(!save_art(&s));
    assert(!export_art(&s) && !export_art(&s));
    assert(!rename("HERO.SPR","COPY.SPR"));
    assert(!rename("HERO.H","HERO.SPR"));
    assert(load_art(&t) && save_art(&s));
    assert(!rename("HERO.SPR","HERO.H"));
    assert(!rename("COPY.SPR","HERO.SPR"));
    assert(fclose(fopen("HERO.STM","wb"))==0);
    s.pixel[0]=7;
    assert(save_art(&s) && !load_art(&t) && t.pixel[0]==0);
    return 0;
}
