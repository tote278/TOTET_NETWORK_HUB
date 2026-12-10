#include "display_link.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
    display_settings_t settings = {.brightness=7,.speed=4,.power=1};
    display_replay_t replay = {0};
    assert(!display_hello(&replay, 6, DISPLAY_ROLE_SLAVE, DISPLAY_ROLE_MASTER));
    assert(display_hello(&replay, 6, DISPLAY_ROLE_MASTER, DISPLAY_ROLE_MASTER));
    const uint8_t pixels[] = {15};
    assert(display_accept(&replay,6,65535) == DISPLAY_NEW);
    assert(display_apply(&settings,TOTET_UART_SET_BRIGHTNESS,pixels,sizeof(pixels)));
    assert(settings.brightness == 15 && settings.revision == 1);
    assert(display_accept(&replay,6,65535) == DISPLAY_DUPLICATE);
    assert(display_accept(&replay,6,0) == DISPLAY_NEW);
    assert(display_accept(&replay,6,65535) == DISPLAY_REJECT);
    assert(display_accept(&replay,7,1) == DISPLAY_REJECT);
    const uint8_t invalid[] = {'A',0,'B'};
    assert(!display_apply(&settings,TOTET_UART_SET_TEXT,invalid,sizeof(invalid)));
    const uint8_t label[] = "TOTET";
    assert(display_apply(&settings,TOTET_UART_SET_TEXT,label,sizeof(label)-1));
    assert(strcmp(settings.text,"TOTET") == 0 && settings.revision == 2);
    assert(display_key(&settings,'4') && settings.mode == DISPLAY_SINE);
    assert(!display_key(&settings,'B'));
    assert(display_key(&settings,'#') && settings.power == 0);
    uint8_t playlist[102] = {4,0,0,0,1,3};
    assert(display_validate_config(playlist,sizeof(playlist)));
    assert(!display_validate_config(playlist,sizeof(playlist)-1));
    playlist[5]=4;
    assert(!display_validate_config(playlist,sizeof(playlist)));
    uint8_t preset[58] = {3,0,0,0,1,DISPLAY_TEXT,5,4,1};
    preset[57]='Z';
    assert(display_validate_config(preset,sizeof(preset)));
    preset[20]=99;
    assert(!display_validate_config(preset,sizeof(preset)));
    uint8_t orientation[]={DISPLAY_STUDIO_SETTINGS,0,0,0,9,3,1,3,2,1,0,40};
    assert(display_validate_config(orientation,sizeof(orientation)));
    orientation[10]=1;
    assert(!display_validate_config(orientation,sizeof(orientation)));
    const uint8_t diagnostic[]={DISPLAY_STUDIO_DIAGNOSTIC,0,0,0,9,6};
    assert(display_validate_config(diagnostic,sizeof(diagnostic)));
    uint8_t font[]={DISPLAY_STUDIO_GLYPH,0,0,0,9,'A',1,1,16,31};
    assert(display_validate_config(font,sizeof(font)));
    font[9]=32;
    assert(!display_validate_config(font,sizeof(font)));
    uint8_t timeline[108]={DISPLAY_STUDIO_TIMELINE,0,0,0,9,3,0,100};
    timeline[40]=1; timeline[41]=255; timeline[74]=39; timeline[75]=16;
    assert(display_validate_config(timeline,sizeof(timeline)));
    timeline[75]=17;
    assert(!display_validate_config(timeline,sizeof(timeline)));
    assert(!display_validate_config(timeline,sizeof(timeline)-1));
    assert(display_key(&settings,'1') && settings.mode==DISPLAY_CLOCK);
    assert(display_key(&settings,'2') && settings.mode==DISPLAY_DATE);
    assert(display_key(&settings,'3') && settings.mode==DISPLAY_TEXT);
    puts("PASS display command bounds, ACK replay gate, keypad and revision");
}
