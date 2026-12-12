#include "cv.h"
#include <stdlib.h>
#include <string.h>
#define W 40
#define H 30

static void hsv(int r,int g,int b,int *a)
{
    int hi=r>g?r:g,lo=r<g?r:g;
    if(b>hi) hi=b;
    if(b<lo) lo=b;
    int d=hi-lo;
    int h=!d?0:hi==r?60*(g-b)/d:hi==g?120+60*(b-r)/d:240+60*(r-g)/d;
    a[0]=(h+360)%360;
    a[1]=hi?100*d/hi:0;
    a[2]=(hi*100+127)/255;
}
static const char *name(const int *h)
{
    if(h[2]<15) return "BLACK";
    if(h[1]<20) return h[2]>80?"WHITE":"GRAY";
    return h[0]<15?"RED":h[0]<45?"ORANGE":h[0]<72?"YELLOW":h[0]<165?"GREEN":
           h[0]<200?"CYAN":h[0]<260?"BLUE":h[0]<300?"PURPLE":h[0]<345?"PINK":"RED";
}
static bool similar(const int *a,const int *b)
{
    if (a[2]<15) return b[2]<18;
    if (a[1]<20) return b[1]<24 && abs(a[2]-b[2])<18;
    int d=abs(a[0]-b[0]);
    return (d<18 || d>342) && b[1]>=20 && b[2]>=15 && abs(a[1]-b[1])<45;
}

void cv_detect(cv_state_t *v,const uint8_t *rgb,int w,int h,const selection_t *s,result_t *out)
{
    bool color=s->type==COLOR;
    if(color){
        int n=0;
        for(int y=h*s->y/100;y<h*(s->y+s->h)/100;y++)
            for(int x=w*s->x/100;x<w*(s->x+s->w)/100;x++){
                for(int c=0;c<3;c++) out->rgb[c]+=rgb[3*(y*w+x)+c];
                n++;
            }
        if(!n) return;
        for(int c=0;c<3;c++) out->rgb[c]/=n;
        hsv(out->rgb[0],out->rgb[1],out->rgb[2],out->hsv);
        if(!v->ready){
            memcpy(v->target,out->hsv,sizeof(v->target));
            v->cx=(s->x*2+s->w)*W/200;v->cy=(s->y*2+s->h)*H/200;
        }
    }
    for(int i=0;i<W*H;i++){
        const uint8_t *p=rgb+3*(((i/W*2+1)*h/(2*H))*w+(i%W*2+1)*w/(2*W));
        int gray=(77*p[0]+150*p[1]+29*p[2])>>8;
        int a[3];hsv(p[0],p[1],p[2],a);
        v->mask[i]=color?similar(v->target,a):s->type==BLOB?gray>=128:v->ready && abs(gray-v->prev[i])>=30;
        v->prev[i]=gray;
    }
    v->ready=true;
    int best=-100000,bx=0,by=0;
    for(int i=0;i<W*H;i++) if(v->mask[i]){
        int n=1,left=W,right=0,top=H,bottom=0;
        v->queue[0]=i;v->mask[i]=0;
        for(int j=0;j<n;j++){
            int k=v->queue[j],x=k%W,y=k/W;
            if(x<left) left=x;
            if(x>right) right=x;
            if(y<top) top=y;
            if(y>bottom) bottom=y;
            int adj[]={x?k-1:-1,x<W-1?k+1:-1,k-W,k+W};
            for(int m=0;m<4;m++){
                int a=adj[m];
                if(a>=0 && a<W*H && v->mask[a]){v->mask[a]=0;v->queue[n++]=a;}
            }
        }
        float fill=(float)n/((right-left+1)*(bottom-top+1));
        if(n<6 || fill*100<s->score) continue;
        int x=(left+right)/2,y=(top+bottom)/2;
        int score=n-4*(abs(x-v->cx)+abs(y-v->cy));
        if(score<=best) continue;
        best=score;bx=x;by=y;
        out->boxes[0]=(box_t){left*w/W,top*h/H,(right+1)*w/W-1,(bottom+1)*h/H-1,0,fill,color?name(v->target):s->type==BLOB?(fill>.9f?"RECT":fill>.68f?"ROUND":"BLOB"):"MOTION"};
        out->count=1;
    }
    if(out->count){
        if(!v->track || v->lost>=4) v->track++;
        out->track=v->track;
        v->cx=bx;v->cy=by;v->lost=0;
    }else if(v->lost<4) v->lost++;
}

// Produce one monochrome column per byte. Crop to ROI before sampling.
void pixel_art(const uint8_t *rgb,int w,int h,int mode,uint8_t *out){
    static const uint8_t bayer[16]={0,8,2,10,12,4,14,6,3,11,1,9,15,7,13,5};
    for(int x=0;x<32;x++){
        out[x]=0;
        for(int y=0;y<8;y++){
            int sx=x*w/32,sy=y*h/8;
            const uint8_t *p=rgb+(sx+sy*w)*3;
            int intensity=(77*p[0]+150*p[1]+29*p[2])>>8;
            bool on=intensity>=128;
            if(mode==2) on=intensity>=8+bayer[(y%4)*4+x%4]*16;
            if(mode==3){
                const uint8_t *q=rgb+3*((x?(x-1)*w/32:sx)+sy*w);
                const uint8_t *r=rgb+3*(sx+(y?(y-1)*h/8:sy)*w);
                on=abs(intensity-((77*q[0]+150*q[1]+29*q[2])>>8))>36 ||
                   abs(intensity-((77*r[0]+150*r[1]+29*r[2])>>8))>36;
            }
            if(mode==4) on=intensity<128;
            if(on) out[x]|=1<<y;
        }
    }
}
