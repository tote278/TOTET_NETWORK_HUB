#pragma once
#include <stdint.h>

struct FontOverrides {
    uint8_t columns[95][3] = {}; // Bit 7 in the first column marks an override.
};

struct ScreenFrame {
    uint8_t columns[32] = {};
    void dot(int x, int y);
    void text(const char *value, int start, const FontOverrides *font = nullptr);
    void clockText(const char *label);
    void scrollText(const char *value, uint64_t elapsedMs, uint8_t speed, const FontOverrides *font = nullptr);
};

struct Orientation {
    uint8_t rotation = 0; // Per-module clockwise quarter turns after mirroring.
    uint8_t mirror = 0;    // Per-module horizontal mirror.
    uint8_t order[4] = {3, 2, 1, 0}; // Device index, DIN first, for each left-to-right tile.
    bool valid() const;
};

void mapDigits(const ScreenFrame &frame, const Orientation &orientation, uint8_t (&digits)[8][4]);
int scrollX(uint64_t elapsedMs, unsigned width, uint8_t speed);
uint8_t timelineFrame(uint64_t elapsedMs, const uint16_t *durations, uint8_t count);
ScreenFrame diagnosticFrame(uint8_t pattern, uint64_t elapsedMs);

struct ModeTimer {
    uint64_t started = 0;
    uint8_t mode = 255;
    uint64_t elapsed(uint8_t next, uint64_t now);
};

class ClockState {
    uint32_t anchorUtc = 0;
    uint64_t anchorMs = 0, receivedMs = 0;
public:
    bool valid() const { return anchorUtc != 0; }
    bool sync(uint32_t epochSeconds, uint64_t nowMs);
    uint32_t utc(uint64_t nowMs) const;
    uint64_t age(uint64_t nowMs) const { return nowMs - receivedMs; }
    bool labels(uint64_t nowMs, char (&label)[11], bool date = true) const;
};
