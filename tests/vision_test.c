#include "cv.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
static unsigned char rgb[160*120*3];
static void paint(int x0){
    memset(rgb,0,sizeof(rgb));
    for(int y=36;y<84;y++)for(int x=x0;x<x0+32;x++) rgb[(y*160+x)*3]=255;
}
int main(void){
    cv_state_t v={0};
    result_t r={0};
    selection_t s={COLOR,50,45,45,45,10,10,0};
    paint(64);
    cv_detect(&v,rgb,160,120,&s,&r);
    assert(r.count==1 && !strcmp(r.boxes[0].label,"RED") && r.rgb[0]==255);
    assert(!r.hsv[0] && r.hsv[1]==100 && r.hsv[2]==100);
    int x=r.boxes[0].x;
    paint(96);r=(result_t){0};
    cv_detect(&v,rgb,160,120,&s,&r);
    assert(r.count==1 && r.boxes[0].x>x && r.track==1);
    memset(rgb,0,sizeof(rgb));r=(result_t){0};
    cv_detect(&v,rgb,160,120,&s,&r);
    assert(!r.count);
    v=(cv_state_t){0};s.type=MOTION;
    cv_detect(&v,rgb,160,120,&s,&r);assert(!r.count);
    paint(48);cv_detect(&v,rgb,160,120,&s,&r);assert(r.count==1);
    r=(result_t){0};cv_detect(&v,rgb,160,120,&s,&r);assert(!r.count);
    pixel_art(rgb,160,120,1,r.pixel);
    assert(r.pixel[0]==0);
    memset(rgb,255,sizeof(rgb));pixel_art(rgb,160,120,2,r.pixel);
    for(int i=0;i<32;i++) assert(r.pixel[i]==255);
    pixel_art(rgb,160,120,3,r.pixel);assert(r.pixel[29]==0);
    r=(result_t){0};s.type=BLOB;
    cv_detect(&v,rgb,160,120,&s,&r);
    assert(r.count==1 && !strcmp(r.boxes[0].label,"RECT"));
    puts("PASS RGB HSV ROI track loss motion");
}
