#include "peripheral_model.h"
#include "iot_link.h"
#include <cassert>
#include <cstdio>
#include <cstring>

int main()
{
    const AxisCalibration axis{150,2000,3900,100,100,false};
    assert(axis.valid() && axis.value(2000)==0 && axis.value(2050)==0);
    assert(axis.value(150)==-1000 && axis.value(3900)==1000);
    AxisCalibration reverse=axis;
    reverse.invert=true;
    assert(reverse.value(3900)==-1000 && reverse.value(150)==1000);
    reverse.center=150;
    assert(!reverse.valid() && reverse.value(3200)==0);
    assert(joystickDirection(300,300)==IOT_RIGHT && joystickDirection(200,-400)==IOT_UP);
    assert(joystickDirection(0,0)==IOT_CENTER);

    ButtonGesture button;
    assert(button.update(false,0)==0 && button.update(true,10)==0);
    assert(button.update(false,20)==0 && button.update(true,100)==0);
    assert(button.update(true,135)==0 && button.update(false,190)==0);
    assert(button.update(false,230)==IOT_SHORT);
    assert(button.update(true,300)==0 && button.update(true,335)==0);
    assert(button.update(true,985)==IOT_LONG && button.update(true,1185)==IOT_REPEAT);
    assert(button.update(false,1200)==0 && button.update(false,1240)==0);

    const uint8_t packet[]={45,2,23,4,74};
    uint16_t highs[40];
    for (unsigned i=0;i<40;++i) highs[i]=(packet[i/8]&(0x80>>(i%8))) ? 70 : 28;
    int16_t temperature=0;
    uint16_t humidity=0;
    assert(decodeDht11(highs,40,temperature,humidity) && temperature==234 && humidity==452);
    assert(!decodeDht11(highs,39,temperature,humidity));
    highs[39]=70;
    assert(!decodeDht11(highs,40,temperature,humidity));
    highs[39]=110;
    assert(!decodeDht11(highs,40,temperature,humidity));

    ColorCalibration color;
    const uint32_t hz[]={11000,7000,3000,13000};
    uint8_t rgb[3];
    assert(!color.normalize(hz,rgb));
    for (unsigned k=0;k<4;++k) { color.dark[k]=1000; color.white[k]=13000; }
    assert(color.normalize(hz,rgb) && rgb[0]==212 && rgb[1]==127 && rgb[2]==42);
    color.white[1]=1000;
    assert(!color.normalize(hz,rgb));

    iot_sample_t sample={};
    sample.enabled=IOT_ENVIRONMENT|IOT_COLOR;
    sample.valid=IOT_ENVIRONMENT|IOT_COLOR;
    sample.state[0]=IOT_DISABLED; sample.state[1]=IOT_READY; sample.state[2]=IOT_READY;
    sample.temperature_tenths=234;
    sample.humidity_tenths=452;
    sample.environment_age_ms=3000;
    sample.color_age_ms=222;
    sample.hz[0]=123456;
    sample.game_state=2; sample.game_score=3; sample.game_high[0]=9;
    uint8_t bytes[IOT_SAMPLE_BYTES];
    iot_sample_t decoded={};
    assert(iot_sample_encode(&sample,bytes) && iot_sample_decode(bytes,sizeof(bytes),&decoded));
    assert(decoded.temperature_tenths==234 && decoded.environment_age_ms==3000 && decoded.hz[0]==123456);
    assert(decoded.game_state==2 && decoded.game_score==3 && decoded.game_high[0]==9);
    assert(!iot_sample_decode(bytes,sizeof(bytes)-1,&decoded));
    bytes[0]=0xff;
    assert(!iot_sample_decode(bytes,sizeof(bytes),&decoded));
    sample.valid|=IOT_JOYSTICK;
    assert(!iot_sample_encode(&sample,bytes));
    const uint8_t play[]={IOT_GAME_TRAIL,2}, wrong[]={IOT_GAME_TRAIL,0}, exit[]={IOT_GAME_EXIT,0};
    assert(iot_game_command_valid(play,sizeof(play)) && iot_game_command_valid(exit,sizeof(exit)));
    assert(!iot_game_command_valid(wrong,sizeof(wrong)) && !iot_game_command_valid(exit,sizeof(exit)-1));
    const uint8_t enable[]={IOT_CONFIG_ENABLE,IOT_SWITCH,1};
    const uint8_t rejected[]={IOT_CONFIG_ENABLE,IOT_SWITCH,2};
    const uint8_t calibration[]={IOT_CONFIG_AXIS,1,0,150,7,208,15,60,0,120,100,1};
    const uint8_t snapshot[]={IOT_CONFIG_COLOR_WHITE};
    const uint8_t view[]={IOT_CONFIG_VIEW,IOT_VIEW_TEMP,15};
    const uint8_t expiredView[]={IOT_CONFIG_VIEW,IOT_VIEW_TEMP,61};
    const uint8_t redFixture[]={248,102,104};
    assert(!strcmp(iot_color_label(redFixture),"RED"));
    assert(iot_config_valid(view,sizeof(view)) && !iot_config_valid(expiredView,sizeof(expiredView)));
    assert(iot_config_valid(enable,sizeof(enable)) && iot_config_valid(calibration,sizeof(calibration)));
    assert(iot_config_valid(snapshot,sizeof(snapshot)));
    assert(!iot_config_valid(rejected,sizeof(rejected)) && !iot_config_valid(calibration,sizeof(calibration)-1));
    puts("PASS V0.4 axis calibration, input gestures, DHT11, color calibration and telemetry codec");
}
