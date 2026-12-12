#include "cv.h"
#include "qr_safe.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static uint8_t rgb[320*240*3];
int main(void){
    FILE *f=fopen(".local/vision-fixtures/frames.rgb","rb");
    assert(f);
    const char *names[]={"RED","GREEN","BLUE","WHITE"};
    for(int w=160;w<=320;w*=2){
        int h=w*3/4;
        for(int c=0;c<4;c++){
            cv_state_t state={0};
            int last_x=-1;
            for(int step=0;step<3;step++){
                assert(fread(rgb,w*h*3,1,f)==1);
                selection_t roi={COLOR,50,45,45,45,10,10,0};
                result_t r={0};
                cv_detect(&state,rgb,w,h,&roi,&r);
                if(step==2){assert(!r.count);continue;}
                assert(r.count==1 && !strcmp(names[c],r.boxes[0].label));
                assert(r.track==1 && r.boxes[0].x>last_x);
                if(!step)assert(r.rgb[c%3]>240 && r.hsv[2]>=95);
                last_x=r.boxes[0].x;
            }
        }
        assert(fread(rgb,w*h*3,1,f)==1);
        struct quirc *q=vision_qr_new();
        assert(q && quirc_resize(q,w,h)==0);
        uint8_t *gray=quirc_begin(q,NULL,NULL);
        for(int i=0;i<w*h;i++)gray[i]=(rgb[3*i]*77+rgb[3*i+1]*150+rgb[3*i+2]*29)>>8;
        quirc_end(q);
        assert(quirc_count(q)==1);
        struct quirc_code code;
        quirc_extract(q,0,&code);
        for(int i=0;i<4;i++)assert(code.corners[i].x>=0 && code.corners[i].x<w && code.corners[i].y>=0 && code.corners[i].y<h);
        quirc_destroy(q);
        printf("PASS %dx%d JPEG-derived RGBW ROI, track, loss, QR corners\n",w,h);
    }
    assert(fgetc(f)==EOF);
    fclose(f);
}
