#include "rgb_model.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
    rgb_request_t req={.mode=RGB_STATIC,.color={255,170,64},.brightness=50,.seconds=10};
    uint8_t out[3];
    assert(rgb_request_valid(&req));
    assert(rgb_render(&req,9999,out) && out[0]==127 && out[1]==85 && out[2]==32);
    assert(!rgb_render(&req,10000,out) && !out[0] && !out[1] && !out[2]);
    req.mode=RGB_BLINK;
    assert(rgb_render(&req,400,out) && out[0]==127);
    assert(rgb_render(&req,600,out) && out[0]==0);
    req.mode=RGB_BREATHE;
    assert(rgb_render(&req,0,out) && out[0]==0);
    assert(rgb_render(&req,1500,out) && out[0]==127);
    req.mode=RGB_RAINBOW;
    req.brightness=100;
    assert(rgb_render(&req,0,out) && !memcmp(out,(uint8_t[]){255,0,0},3));
    assert(rgb_render(&req,1000,out) && !memcmp(out,(uint8_t[]){0,255,0},3));
    req.brightness=101;
    assert(!rgb_request_valid(&req));
    const uint8_t primary[]={0,255,0}, white[]={255,255,255}, uneven[]={1,255,0};
    assert(!rgb_diagnostic_request(&req,uneven,false));
    assert(rgb_diagnostic_request(&req,primary,false) && rgb_request_valid(&req));
    assert(rgb_render(&req,0,out) && !memcmp(out,primary,3));
    assert(rgb_render(&req,2999,out) && !memcmp(out,primary,3));
    assert(!rgb_render(&req,3000,out));
    assert(rgb_diagnostic_request(&req,white,true) && req.mode==RGB_DIAG_HIGH);
    assert(rgb_render(&req,1000,out) && !memcmp(out,white,3));
    req.seconds=600;
    assert(!rgb_request_valid(&req));
    assert(rgb_duty_permille(1992,8)==996);
    assert(rgb_duty_permille(0,8)==0 && rgb_duty_permille(8,0)==1000);
    puts("PASS RGB PWM scaling, nonblocking effects and auto-off");
}
