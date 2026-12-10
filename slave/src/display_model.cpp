#include "display_model.h"
#include <stdio.h>
#include <string.h>

namespace {
const uint8_t glyphs[][3] = {
    {31,17,31},{2,31,16},{29,21,23},{21,21,31},{7,4,31},{23,21,29},{31,21,29},{1,1,31},{31,21,31},{23,21,31},
    {30,5,30},{31,21,10},{14,17,17},{31,17,14},{31,21,17},{31,5,1},{14,17,29},{31,4,31},{17,31,17},
    {8,16,15},{31,4,27},{31,16,16},{31,2,31},{31,14,31},{14,17,14},{31,5,2},{14,25,30},{31,13,22},
    {18,21,9},{1,31,1},{15,16,15},{7,24,7},{31,8,31},{27,4,27},{3,28,3},{25,21,19}
};
constexpr uint32_t EarliestUtc = 1704067200u; // 2024-01-01
constexpr uint32_t LatestUtc = 4102444800u;   // 2100-01-01, exclusive

bool leap(unsigned year)
{
    return year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
}
}

void ScreenFrame::dot(int x, int y)
{
    if (x >= 0 && x < 32 && y >= 0 && y < 8) columns[x] |= 1u << y;
}

void ScreenFrame::text(const char *value, int start, const FontOverrides *font)
{
    for (int x = start; *value && x < 32; ++value, x += 4) {
        if (x < -2) continue;
        const unsigned char raw = *value;
        const unsigned char letter = raw >= 'a' && raw <= 'z' ? raw - ('a' - 'A') : raw;
        const int index = letter >= '0' && letter <= '9' ? letter - '0' :
            letter >= 'A' && letter <= 'Z' ? letter - 'A' + 10 : -1;
        const uint8_t *custom = font && letter >= 32 && letter <= 126 ? font->columns[letter-32] : nullptr;
        const uint8_t slash[] = {24,4,3};
        const uint8_t dash[] = {4,4,4};
        const uint8_t colon[] = {0,10,0};
        const uint8_t dot[] = {0,16,0};
        const uint8_t empty[] = {0,0,0};
        const uint8_t *glyph = custom && (custom[0] & 0x80) ? custom : index >= 0 ? glyphs[index] :
            letter == '/' ? slash : letter == '-' ? dash : letter == ':' ? colon : letter == '.' ? dot : empty;
        for (int i = 0; i < 3; ++i) {
            if (x+i >= 0 && x+i < 32) columns[x+i] = (glyph[i] & 0x1f) << 1;
        }
    }
}

bool Orientation::valid() const
{
    if (rotation > 3 || mirror > 1) return false;
    unsigned seen = 0;
    for (uint8_t module : order) {
        if (module > 3 || (seen & (1u << module))) return false;
        seen |= 1u << module;
    }
    return true;
}

void mapDigits(const ScreenFrame &frame, const Orientation &orientation, uint8_t (&digits)[8][4])
{
    memset(digits, 0, sizeof(digits));
    for (unsigned x = 0; x < 32; ++x) {
        const uint8_t device = orientation.order[x/8];
        for (unsigned row = 0; row < 8; ++row) {
            if (!(frame.columns[x] & (1u << row))) continue;
            unsigned col = orientation.mirror ? 7 - x%8 : x%8;
            unsigned y = row;
            switch (orientation.rotation) {
                case 1: col = 7-row; y = orientation.mirror ? 7-x%8 : x%8; break;
                case 2: col = 7-col; y = 7-row; break;
                case 3: y = 7-col; col = row; break;
            }
            // FC-16 register DIGIT0 is the top row, bit 7 is the left segment.
            digits[y][device] |= 0x80u >> col;
        }
    }
}

uint64_t ModeTimer::elapsed(uint8_t next, uint64_t now)
{
    if (mode != next) { mode = next; started = now; }
    return now - started;
}

int scrollX(uint64_t elapsedMs, unsigned width, uint8_t speed)
{
    const unsigned pixelsPerSecond = 2u + 2u * speed;
    return 32 - static_cast<int>((elapsedMs * pixelsPerSecond / 1000) % (32 + width));
}

uint8_t timelineFrame(uint64_t elapsedMs, const uint16_t *durations, uint8_t count)
{
    unsigned total = 0;
    for (unsigned i = 0; i < count; ++i) total += durations[i];
    if (!total) return 0;
    unsigned offset = elapsedMs % total;
    for (uint8_t i = 0; i < count; ++i) {
        if (offset < durations[i]) return i;
        offset -= durations[i];
    }
    return 0;
}

ScreenFrame diagnosticFrame(uint8_t pattern, uint64_t elapsedMs)
{
    ScreenFrame frame;
    const unsigned tick = elapsedMs / 200;
    switch (pattern) {
    case 1: {
        const unsigned corner = (elapsedMs / 500) % 4;
        frame.dot(corner % 2 ? 31 : 0, corner / 2 ? 7 : 0);
        break;
    }
    case 2:
        for (unsigned x = 0; x < 32; ++x) frame.dot(x,tick%8);
        break;
    case 3:
        frame.columns[tick%32] = 255;
        break;
    case 4:
        for (unsigned i = 0; i < 4; ++i) {
            const char label[] = {static_cast<char>('1'+i),0};
            frame.text(label,8*i+2);
        }
        break;
    case 5: frame.text("ABCD",8); break;
    case 6: frame.text("TOTET",6); break;
    }
    return frame;
}

bool ClockState::sync(uint32_t epochSeconds, uint64_t nowMs)
{
    if (epochSeconds < EarliestUtc || epochSeconds >= LatestUtc) return false;
    const int64_t delta = static_cast<int64_t>(epochSeconds) - utc(nowMs);
    // Whole-second UART samples have quantization error. Keep the sub-second phase
    // for adjacent samples and re-anchor for a real clock correction.
    if (!valid() || delta < -1 || delta > 1) {
        anchorUtc = epochSeconds;
        anchorMs = nowMs;
    }
    receivedMs = nowMs;
    return true;
}

uint32_t ClockState::utc(uint64_t nowMs) const
{
    return valid() ? anchorUtc + (nowMs - anchorMs) / 1000 : 0;
}

bool ClockState::labels(uint64_t nowMs, char (&label)[11], bool date) const
{
    if (!valid()) return false;
    const uint64_t local = static_cast<uint64_t>(utc(nowMs)) + 7u * 3600u;
    if (!date) {
        const unsigned hour = (local / 3600u) % 24u, minute = (local / 60u) % 60u;
        snprintf(label, sizeof(label), "%02u%c%02u", hour, local % 2u ? ' ' : ':', minute);
        return true;
    }
    unsigned day = local / 86400u, year = 1970;
    while (day >= (leap(year) ? 366u : 365u)) day -= leap(year++) ? 366u : 365u;
    constexpr unsigned days[] = {31,28,31,30,31,30,31,31,30,31,30,31};
    unsigned month = 0;
    for (; month < 11; ++month) {
        const unsigned length = days[month] + (month == 1 && leap(year));
        if (day < length) break;
        day -= length;
    }
    snprintf(label, sizeof(label), "%02u/%02u/%04u", (day%31)+1, month+1, year%10000);
    return true;
}
