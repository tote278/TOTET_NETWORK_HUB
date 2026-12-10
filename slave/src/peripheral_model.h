#pragma once
#include <stddef.h>
#include <stdint.h>

struct AxisCalibration {
    uint16_t low, center, high, deadzone;
    uint8_t sensitivity;
    bool invert;
    bool valid() const;
    int16_t value(uint16_t input) const;
};

uint8_t joystickDirection(int16_t x, int16_t y);

class ButtonGesture {
    uint32_t bouncedAt=0, pressedAt=0, lastRepeat=0;
    bool observed=false, stable=false, held=false;
public:
    uint8_t update(bool pressed, uint32_t now);
};

bool decodeDht11(const uint16_t *highs, size_t count, int16_t &temperature, uint16_t &humidity);

struct ColorCalibration {
    uint32_t dark[4]={}, white[4]={};
    bool normalize(const uint32_t (&measured)[4], uint8_t (&rgb)[3]) const;
};
