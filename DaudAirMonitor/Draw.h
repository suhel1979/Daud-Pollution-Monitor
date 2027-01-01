#pragma once
#include <initializer_list>
#include "AirData.h"
#include "Type.h"
namespace ink {
using namespace airtype;
using Color=uint16_t;
constexpr Color rgb(uint32_t col) {
    return Color(((col>>8)&0xf800) | ((col>>5)&0x07e0) | ((col>>3)&31));
}
constexpr Color bg=rgb(0x08131f), card=rgb(0x122536), strip=rgb(0x0d1d2d),
    track=rgb(0x294254), border=rgb(0x273e50), text=rgb(0xf5faff),
    dim=rgb(0xa5bcce), mint=rgb(0x53e1bb), blue=rgb(0x71c8ff),
    lilac=rgb(0xb29afa), gold=rgb(0xffc479), dark=rgb(0x09202b);
constexpr Color bands[]={rgb(0x53e1a3),rgb(0xffdb62),rgb(0xffa45b),
                         rgb(0xff7774),rgb(0xcf9aff),rgb(0xff68ad)};
inline Color tone(int n){return n>=0&&n<6?bands[n]:n==6?blue:dim;}
constexpr float rad=0.01745329252f;
inline int lo(int a,int b){return a<b?a:b;}
inline int hi(int a,int b){return a>b?a:b;}
inline Color mix(Color a,Color b,int weight) {
    if(weight<=0) return a;
    if(weight>=255) return b;
    const unsigned n=(weight+4)>>3;
    const uint32_t x=(a|((uint32_t)a<<16))&0x07E0F81F;
    const uint32_t y=(b|((uint32_t)b<<16))&0x07E0F81F;
    uint32_t z=((x*(32-n)+y*n)>>5)&0x07E0F81F;
    return Color(z|(z>>16));
}
inline unsigned nextGlyph(const char *&s) {
    uint8_t c=uint8_t(*s++);
    if(c>=32 && c<=126) return c-32;
    unsigned u=0,more=0;
    if((c&224)==192) { u=c&31; more=1; }
    else if((c&240)==224) { u=c&15; more=2; }
    while(more-- && *s && (uint8_t(*s)&192)==128) u=(u<<6)|(uint8_t(*s++)&63);
    const int extra[]={176,181,179,183,8322,8339,8211,8212};
    for(int i=0;i<8;++i) if(u==unsigned(extra[i])) return 95+i;
    return '?'-32;
}
struct Canvas {
    Color *pix;
    explicit Canvas(Color *p):pix(p){}
    static int width(const char *s,Font f,int space=0) {
        int w=0;
        while(*s) { w+=f.glyph[nextGlyph(s)].advance; if(*s) w+=space; }
        return w;
    }
    void dot(int x,int y,Color c,int a=255) {
        if((unsigned)x>=800 || (unsigned)y>=480 || a<=0) return;
        Color &p=pix[y*800+x]; p=a>=255?c:mix(p,c,a);
    }
    void fill(int x,int y,int w,int h,Color c) {
        int l=hi(0,x), r=lo(800,x+w);
        if(l>=r) return;
        for(int j=hi(0,y);j<lo(480,y+h);++j) {
            Color *p=pix+800*j+l;
            for(int k=l;k<r;++k) *p++=c;
        }
    }
    void box(int x,int y,int w,int h,int radius,Color c) {
        int r=lo(lo(w/2,h/2),radius);
        fill(x,y+r,w,h-2*r,c);
        for(int j=0;j<r;++j){
            float d=r-j-.5f;
            float s=r-sqrtf(r*r-d*d);
            int n=int(s)+1;
            int a=int((n-s)*255);
            for(int yy : {y+j,y+h-1-j}) {
                fill(x+n,yy,w-2*n,1,c);
                dot(x+n-1,yy,c,a); dot(x+w-n,yy,c,a);
            }
        }
    }
    void disk(float x,float y,float r,Color c) {
        for (int j=int(y-r-1);j<=int(y+r+1);++j) {
            float dy=j-y;
            float v=(r+.5f)*(r+.5f)-dy*dy;
            if(v<0) continue;
            float t=sqrtf(v);
            for(int i=int(x-t);i<=int(x+t);++i) {
                float d=(i-x)*(i-x)+dy*dy;
                if(d<=(r-.5f)*(r-.5f)) dot(i,j,c);
                else dot(i,j,c,int((r+.5f-sqrtf(d))*255));
            }
        }
    }
    void line(float x,float y,float x2,float y2,float w,Color c) {
        float dx=x2-x, dy=y2-y, l2=dx*dx+dy*dy, r=w*.5f;
        if(l2<.001f){disk(x,y,r,c);return;}
        int x0=int(fminf(x,x2)-r-1),x1=int(fmaxf(x,x2)+r+1);
        int y0=int(fminf(y,y2)-r-1),y1=int(fmaxf(y,y2)+r+1);
        float inv=1.f/l2;
        for(int j=y0;j<=y1;++j)for(int i=x0;i<=x1;++i){
            float t=((i-x)*dx+(j-y)*dy)*inv;
            t=t<0?0:t>1?1:t;
            float u=i-x-t*dx,v=j-y-t*dy;
            float d=u*u+v*v;
            if(d<=(r-.5f)*(r-.5f)) dot(i,j,c);
            else if(d<(r+.5f)*(r+.5f)) dot(i,j,c,int((r+.5f-sqrtf(d))*255));
        }
    }
    void arc(float x,float y,float r,float start,float end,float w,Color c) {
        if(end<=start) return;
        int n=hi(3,int((end-start)*rad*r/4.f)+1);
        float a=(end-start)*rad/n, cs=cosf(a),sn=sinf(a);
        float dx=r*cosf(start*rad),dy=r*sinf(start*rad);
        for(int k=0;k<n;++k) {
            float u=dx*cs-dy*sn,v=dx*sn+dy*cs;
            line(x+dx,y+dy,x+u,y+v,w,c); dx=u;dy=v;
        }
    }
    void print(int x,int baseline,const char* s,Font f,Color c,int align=-1,int space=0) {
        if(align>=0) x-=width(s,f,space)/(align==0?2:1);
        while(*s) {
            const Glyph &g=f.glyph[nextGlyph(s)];
            const uint8_t *p=f.data+g.offset;
            unsigned k=0;
            for (int y=0;y<g.h;++y) for(int j=0;j<g.w;++j,++k) {
                int a=(k&1) ? (p[k>>1]&15) : (p[k>>1]>>4);
                if(a) dot(x+g.left+j,baseline+g.top+y,c,a*17);
            }
            x+=g.advance+space;
        }
    }
    void center(int x,int y,const char *s,Font f,Color c,int space=0) { print(x,y,s,f,c,0,space); }
    void right(int x,int y,const char *s,Font f,Color c) { print(x,y,s,f,c,1); }
};
}
