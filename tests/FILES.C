#include "ART.H"
#include <assert.h>
#include <string.h>
#include <stdio.h>
static void check_transforms(void)
{
    Sprite a, b;
    int i;
    /* Give every position a distinct marker to test the permutation. */
    for (i=0;i<256;i++) a.pixel[i]=i;
    b=transform(a,FLIP_HORIZONTAL);
    for (i=0;i<256;i++) assert(b.pixel[i]==(i^15));
    b=transform(b,FLIP_HORIZONTAL);
    assert(!memcmp(&a,&b,sizeof a));
    b=transform(a,FLIP_VERTICAL);
    for (i=0;i<256;i++) assert(b.pixel[i]==(i^240));
    b=transform(b,FLIP_VERTICAL);
    assert(!memcmp(&a,&b,sizeof a));
    b=transform(a,ROTATE_RIGHT);
    for (i=0;i<256;i++) assert(b.pixel[i]==(15-i%16)*16+i/16);
    for (i=0;i<3;i++) b=transform(b,ROTATE_RIGHT);
    assert(!memcmp(&a,&b,sizeof a));
}

int main(int argc, char **argv)
{
    Sprite s = {{0}}, t;
    int i;
    Sheet a,b;
    check_transforms();
    if (argc>1 && !strcmp(argv[1],"sheet")) {
        return load_sheet(&a)!=NULL || export_sheet(&a)!=NULL;
    }
    for (i=0;i<FRAMES*256;i++)
        a.frame[i/256].pixel[i%256]=(i+i/256)%16;
    assert(!save_sheet(&a) && !load_sheet(&b));
    assert(!memcmp(&a,&b,sizeof a));
    assert(!save_sheet(&a) && !export_sheet(&a) && !export_sheet(&a));
    a.frame[3].pixel[255]=16;
    assert(save_sheet(&a) && export_sheet(&a));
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
