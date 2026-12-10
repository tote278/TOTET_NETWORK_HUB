#include "peripheral_model.h"
#include "iot_link.h"
#include <stdlib.h>

bool AxisCalibration::valid() const
{
    return high<=4095 && low+64<=center && center+64<=high && deadzone<=400 &&
        sensitivity>=25 && sensitivity<=200;
}

int16_t AxisCalibration::value(uint16_t input) const
{
    if (!valid()) return 0;
    const int displacement=static_cast<int>(input)-center;
    const int range=displacement<0 ? center-low : high-center;
    const int scaled=abs(displacement)*1000/range;
    if (scaled<=deadzone) return 0;
    int magnitude=(scaled-deadzone)*10*sensitivity/(1000-deadzone);
    if (magnitude>1000) magnitude=1000;
    return (displacement<0)!=invert ? -magnitude : magnitude;
}

uint8_t joystickDirection(int16_t x, int16_t y)
{
    if (!x && !y) return IOT_CENTER;
    if (abs(x)>=abs(y)) return x<0 ? IOT_LEFT : IOT_RIGHT;
    return y<0 ? IOT_UP : IOT_DOWN;
}

uint8_t ButtonGesture::update(bool pressed,uint32_t now)
{
    if (pressed!=observed) { observed=pressed; bouncedAt=now; }
    if (observed!=stable && now-bouncedAt>=30) {
        stable=observed;
        if (!stable) return held ? 0 : IOT_SHORT;
        pressedAt=now; held=false;
    }
    if (!stable || !pressed || now-pressedAt<650) return 0;
    if (!held) { held=true; lastRepeat=now; return IOT_LONG; }
    if (now-lastRepeat<200) return 0;
    lastRepeat=now;
    return IOT_REPEAT;
}

bool decodeDht11(const uint16_t *highs,size_t count,int16_t &temperature,uint16_t &humidity)
{
    if (count!=40) return false;
    uint8_t bytes[5]={};
    for (unsigned i=0;i<40;++i) {
        if (highs[i]<15 || highs[i]>90 || (highs[i]>40 && highs[i]<55)) return false;
        bytes[i/8]=(bytes[i/8]<<1)|(highs[i]>=55);
    }
    if (static_cast<uint8_t>(bytes[0]+bytes[1]+bytes[2]+bytes[3])!=bytes[4] ||
        bytes[0]>100 || bytes[1]>9 || bytes[2]>60 || (bytes[3]&0x7f)>9) return false;
    const unsigned rh=10*bytes[0]+bytes[1];
    if (rh>1000) return false;
    humidity=rh;
    const int t=10*bytes[2]+(bytes[3]&0x7f);
    temperature=(bytes[3]&0x80) ? -t : t;
    return temperature>=-400;
}

bool ColorCalibration::normalize(const uint32_t (&hz)[4],uint8_t (&rgb)[3]) const
{
    if (!hz[3] || !dark[3]) return false;
    for (unsigned i=0;i<4;++i) if (white[i]<=dark[i] || white[i]-dark[i]<100) return false;
    for (unsigned i=0;i<3;++i) {
        const uint32_t net=hz[i]>dark[i] ? hz[i]-dark[i] : 0;
        const uint32_t span=white[i]-dark[i];
        rgb[i]=net>=span ? 255 : uint64_t(net)*255/span;
    }
    return true;
}
