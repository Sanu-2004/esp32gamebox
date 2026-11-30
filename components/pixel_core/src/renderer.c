#include "pixel/render.h"
#include <ctype.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

static int clip_bound(int64_t n,int limit) { return n<0?0:n>limit?limit:(int)n; }
void px_clip(Renderer *r,int x,int y,int w,int h) {
    r->x0=clip_bound(x,PX_WIDTH); r->y0=clip_bound(y,PX_HEIGHT);
    r->x1=clip_bound((int64_t)x+(w>0?w:0),PX_WIDTH);
    r->y1=clip_bound((int64_t)y+(h>0?h:0),PX_HEIGHT);
}
void px_clear(Renderer *r) {
    memset(r->pixels,0,sizeof r->pixels);
    px_clip(r,0,0,PX_WIDTH,PX_HEIGHT);
}
static bool inside(const Renderer *r,int x,int y) {
    return x>=r->x0 && x<r->x1 && y>=r->y0 && y<r->y1;
}
void px_pixel(Renderer *r,int x,int y,bool on) {
    if (!inside(r,x,y)) return;
    {
        uint8_t *p=&r->pixels[x+PX_WIDTH*(y>>3)];
        uint8_t mask=(uint8_t)(1u<<(y&7));
        if (on) *p|=mask; else *p&=(uint8_t)~mask;
    }
}
bool px_get(const Renderer *r,int x,int y) {
    return (unsigned)x<PX_WIDTH && (unsigned)y<PX_HEIGHT &&
        ((r->pixels[x+PX_WIDTH*(y>>3)]>>(y&7))&1);
}
void px_invert(Renderer *r,int x,int y) { px_pixel(r,x,y,!px_get(r,x,y)); }
void px_fill(Renderer *r,int x,int y,int w,int h) {
    if (w<=0 || h<=0) return;
    int end_x=clip_bound((int64_t)x+w,r->x1),end_y=clip_bound((int64_t)y+h,r->y1);
    for (int row=y<r->y0?r->y0:y;row<end_y;++row)
        for (int col=x<r->x0?r->x0:x;col<end_x;++col)
            r->pixels[col+PX_WIDTH*(row>>3)]|=(uint8_t)(1u<<(row&7));
}
void px_hline(Renderer *r,int x,int y,int w) { px_fill(r,x,y,w,1); }
void px_vline(Renderer *r,int x,int y,int h) { px_fill(r,x,y,1,h); }
void px_rect(Renderer *r,int x,int y,int w,int h) {
    if (w<=0 || h<=0) return;
    px_hline(r,x,y,w); px_vline(r,x,y,h);
    int64_t right=(int64_t)x+w-1,bottom=(int64_t)y+h-1;
    if (right<INT_MAX) px_vline(r,(int)right,y,h);
    if (bottom<INT_MAX) px_hline(r,x,(int)bottom,w);
}
static bool clip_line(const Renderer *r,int *x,int *y,int *u,int *v) {
    if (r->x0>=r->x1 || r->y0>=r->y1) return false;
    if (inside(r,*x,*y) && inside(r,*u,*v)) return true;
    double dx=(double)*u-*x,dy=(double)*v-*y,lo=0,hi=1;
    double p[4]={-dx,dx,-dy,dy};
    double q[4]={(double)*x-r->x0,r->x1-1.0-*x,(double)*y-r->y0,r->y1-1.0-*y};
    for (unsigned i=0;i<4;++i) {
        if (p[i]==0) { if (q[i]<0) return false; continue; }
        double t=q[i]/p[i];
        if (p[i]<0) { if(t>lo) lo=t; }
        else if(t<hi) hi=t;
        if (lo>hi) return false;
    }
    *u=(int)(*x+hi*dx+0.5); *v=(int)(*y+hi*dy+0.5);
    *x=(int)(*x+lo*dx+0.5); *y=(int)(*y+lo*dy+0.5);
    return true;
}
void px_line(Renderer *r,int x,int y,int u,int v) {
    if (!clip_line(r,&x,&y,&u,&v)) return;
    int dx=abs(u-x),dy=-abs(v-y),sx=x<u?1:-1,sy=y<v?1:-1,err=dx+dy;
    for (;;) {
        px_pixel(r,x,y,true);
        if (x==u && y==v) break;
        int twice=err*2;
        if (twice>=dy) { err+=dy; x+=sx; }
        if (twice<=dx) { err+=dx; y+=sy; }
    }
}
void px_circle(Renderer *r,int x,int y,int radius,bool filled) {
    if (radius<0) return;
    int64_t rad=radius, outer=rad*rad+rad, inner=rad*rad-rad;
    int xmin=clip_bound((int64_t)x-rad,PX_WIDTH), xmax=clip_bound((int64_t)x+rad+1,PX_WIDTH);
    int ymin=clip_bound((int64_t)y-rad,PX_HEIGHT), ymax=clip_bound((int64_t)y+rad+1,PX_HEIGHT);
    for (int j=ymin;j<ymax;++j)
        for (int i=xmin;i<xmax;++i) {
            int64_t dx=(int64_t)x-i,dy=(int64_t)y-j, xx=dx*dx, yy=dy*dy;
            if (yy<=outer && xx<=outer-yy && (filled || xx>=inner-yy)) px_pixel(r,i,j,true);
        }
}
void px_triangle(Renderer *r,int ax,int ay,int bx,int by,int cx,int cy) {
    px_line(r,ax,ay,bx,by); px_line(r,bx,by,cx,cy); px_line(r,cx,cy,ax,ay);
}
void px_sprite(Renderer *r,int x,int y,int w,int h,const uint8_t *rows,SpriteMode mode) {
    if (!rows || w<=0 || h<=0) return;
    size_t stride=((size_t)w+7)/8;
    if ((size_t)h>SIZE_MAX/stride) return;
    int end_x=clip_bound((int64_t)x+w,r->x1), end_y=clip_bound((int64_t)y+h,r->y1);
    for (int j=y<r->y0?r->y0:y;j<end_y;++j)
        for (int i=x<r->x0?r->x0:x;i<end_x;++i) {
            size_t col=(size_t)((int64_t)i-x), row=(size_t)((int64_t)j-y);
            bool on=(rows[row*stride+col/8]&(0x80u>>(col%8)))!=0;
            if (mode==PX_XOR) { if(on) px_invert(r,i,j); }
            else if (on || mode==PX_OPAQUE) px_pixel(r,i,j,on);
        }
}
/* Original 3x5 glyphs, packed low-bit-first across each row. */
static const uint16_t font[91-32]={
    ['0'-' ']=0x7b6f,
    ['1'-' ']=0x749a,
    ['2'-' ']=0x73e7,
    ['3'-' ']=0x79a7,
    ['4'-' ']=0x49ed,
    ['5'-' ']=0x79cf,
    ['6'-' ']=0x7bcf,
    ['7'-' ']=0x24a7,
    ['8'-' ']=0x7bef,
    ['9'-' ']=0x79ef,
    ['A'-' ']=0x5bea,
    ['B'-' ']=0x3aeb,
    ['C'-' ']=0x624e,
    ['D'-' ']=0x3b6b,
    ['E'-' ']=0x72cf,
    ['F'-' ']=0x12cf,
    ['G'-' ']=0x6b4e,
    ['H'-' ']=0x5bed,
    ['I'-' ']=0x7497,
    ['J'-' ']=0x2b24,
    ['K'-' ']=0x5aed,
    ['L'-' ']=0x7249,
    ['M'-' ']=0x5bfd,
    ['N'-' ']=0x5ffd,
    ['O'-' ']=0x2b6a,
    ['P'-' ']=0x12eb,
    ['Q'-' ']=0x4d6a,
    ['R'-' ']=0x5aeb,
    ['S'-' ']=0x388e,
    ['T'-' ']=0x2497,
    ['U'-' ']=0x7b6d,
    ['V'-' ']=0x2b6d,
    ['W'-' ']=0x5fed,
    ['X'-' ']=0x5aad,
    ['Y'-' ']=0x24ad,
    ['Z'-' ']=0x72a7,
    ['.'-' ']=0x2000,
    [','-' ']=0x1400,
    [':'-' ']=0x410,
    [';'-' ']=0x1410,
    ['-'-' ']=0x1c0,
    ['+'-' ']=0x5d0,
    ['/'-' ']=0x12a4,
    ['?'-' ']=0x20a3,
    ['!'-' ']=0x2092,
    ['<'-' ']=0x4454,
    ['>'-' ']=0x1511,
    ['='-' ']=0xe38,
    ['%'-' ']=0x52a5,
    ['('-' ']=0x4494,
    [')'-' ']=0x1491,
};
int px_measure(const char *s) {
    size_t len=strlen(s);
    return !len?0:len>(size_t)(INT_MAX/4)?INT_MAX:(int)len*4-1;
}
void px_text(Renderer *r,int x,int y,const char *s) {
    for (int64_t start=x;*s && start<r->x1;start+=4,++s) {
        int c=toupper((unsigned char)*s);
        uint16_t glyph=(c>=' ' && c<='Z')?font[c-' ']:font['?'-' '];
        if (start+2<r->x0 || y<=-5 || y>=PX_HEIGHT) continue;
        for (int j=0;j<5;++j)
            for (int i=0;i<3;++i)
                if ((glyph>>(j*3+i))&1) px_pixel(r,(int)start+i,y+j,true);
    }
}
void px_number(Renderer *r,int x,int y,uint32_t n) {
    char s[11]; unsigned pos=10;
    s[pos]=0;
    do { s[--pos]=(char)('0'+n%10); n/=10; } while(n);
    px_text(r,x,y,s+pos);
}
int px_wrap_text(Renderer *r,int x,int y,int width,int lines,const char *text) {
    int max=(int)(((int64_t)width+1)/4);
    if (max<=0) return 0;
    if (max>32) max=32;
    int count=0;
    while (*text && count<lines) {
        while (*text==' ') ++text;
        if (!*text) break;
        char row[33]; int n=0,last_space=0;
        while (n<max && text[n] && text[n]!='\n') {
            if (text[n]==' ') last_space=n;
            ++n;
        }
        if (n==max && text[n] && text[n]!=' ' && text[n]!='\n' && last_space)
            n=last_space;
        memcpy(row,text,(size_t)n); row[n]=0;
        px_text(r,x,y+7*count,row);
        text+=n;
        if (*text=='\n') ++text;
        ++count;
    }
    return count;
}
