#include "display_model.h"

namespace {
constexpr int ScreenWidth = 32;
constexpr int Tracking = 1;
constexpr int RepeatGap = 6;

struct Glyph {
    uint8_t width;
    uint8_t rows[8];
};

// Hand-drawn rows, top to bottom. The left pixel is bit (width - 1).
constexpr Glyph digits[] = {
    {6,{0b011110,0b100001,0b100001,0b100001,0b100001,0b100001,0b100001,0b011110}}, // 0
    {6,{0b001100,0b011100,0b001100,0b001100,0b001100,0b001100,0b001100,0b111111}}, // 1
    {6,{0b011110,0b100001,0b000001,0b000010,0b001100,0b010000,0b100000,0b111111}}, // 2
    {6,{0b111110,0b000001,0b000001,0b011110,0b000001,0b000001,0b100001,0b011110}}, // 3
    {6,{0b100010,0b100010,0b100010,0b100010,0b111111,0b000010,0b000010,0b000010}}, // 4
    {6,{0b111111,0b100000,0b100000,0b111110,0b000001,0b000001,0b100001,0b011110}}, // 5
    {6,{0b011110,0b100001,0b100000,0b111110,0b100001,0b100001,0b100001,0b011110}}, // 6
    {6,{0b111111,0b000001,0b000010,0b000100,0b001000,0b010000,0b010000,0b010000}}, // 7
    {6,{0b011110,0b100001,0b100001,0b011110,0b100001,0b100001,0b100001,0b011110}}, // 8
    {6,{0b011110,0b100001,0b100001,0b100001,0b011111,0b000001,0b100001,0b011110}}, // 9
};
constexpr Glyph letters[] = {
    {5,{0b01110,0b10001,0b10001,0b10001,0b11111,0b10001,0b10001,0b10001}}, // A
    {5,{0b11110,0b10001,0b10001,0b11110,0b10001,0b10001,0b10001,0b11110}}, // B
    {5,{0b01110,0b10001,0b10000,0b10000,0b10000,0b10000,0b10001,0b01110}}, // C
    {5,{0b11110,0b10001,0b10001,0b10001,0b10001,0b10001,0b10001,0b11110}}, // D
    {5,{0b11111,0b10000,0b10000,0b11110,0b10000,0b10000,0b10000,0b11111}}, // E
    {5,{0b11111,0b10000,0b10000,0b11110,0b10000,0b10000,0b10000,0b10000}}, // F
    {5,{0b01110,0b10001,0b10000,0b10111,0b10001,0b10001,0b10001,0b01110}}, // G
    {5,{0b10001,0b10001,0b10001,0b11111,0b10001,0b10001,0b10001,0b10001}}, // H
    {5,{0b11111,0b00100,0b00100,0b00100,0b00100,0b00100,0b00100,0b11111}}, // I
    {5,{0b00111,0b00010,0b00010,0b00010,0b00010,0b10010,0b10010,0b01100}}, // J
    {5,{0b10001,0b10010,0b10100,0b11000,0b10100,0b10010,0b10001,0b10001}}, // K
    {5,{0b10000,0b10000,0b10000,0b10000,0b10000,0b10000,0b10000,0b11111}}, // L
    {5,{0b10001,0b11011,0b10101,0b10101,0b10001,0b10001,0b10001,0b10001}}, // M
    {5,{0b10001,0b11001,0b11001,0b10101,0b10011,0b10011,0b10001,0b10001}}, // N
    {5,{0b01110,0b10001,0b10001,0b10001,0b10001,0b10001,0b10001,0b01110}}, // O
    {5,{0b11110,0b10001,0b10001,0b10001,0b11110,0b10000,0b10000,0b10000}}, // P
    {5,{0b01110,0b10001,0b10001,0b10001,0b10001,0b10101,0b10010,0b01101}}, // Q
    {5,{0b11110,0b10001,0b10001,0b11110,0b10100,0b10010,0b10001,0b10001}}, // R
    {5,{0b01111,0b10000,0b10000,0b01110,0b00001,0b00001,0b00001,0b11110}}, // S
    {5,{0b11111,0b00100,0b00100,0b00100,0b00100,0b00100,0b00100,0b00100}}, // T
    {5,{0b10001,0b10001,0b10001,0b10001,0b10001,0b10001,0b10001,0b01110}}, // U
    {5,{0b10001,0b10001,0b10001,0b10001,0b10001,0b01010,0b01010,0b00100}}, // V
    {5,{0b10001,0b10001,0b10001,0b10001,0b10101,0b10101,0b11011,0b10001}}, // W
    {5,{0b10001,0b10001,0b01010,0b00100,0b00100,0b01010,0b10001,0b10001}}, // X
    {5,{0b10001,0b10001,0b01010,0b00100,0b00100,0b00100,0b00100,0b00100}}, // Y
    {5,{0b11111,0b00001,0b00010,0b00100,0b00100,0b01000,0b10000,0b11111}}, // Z
};
constexpr Glyph slash = {5,{1,1,2,4,4,8,16,16}};
constexpr Glyph colon = {2,{0,3,3,0,0,3,3,0}};
constexpr Glyph dash = {5,{0,0,0,31,0,0,0,0}};
constexpr Glyph dot = {2,{0,0,0,0,0,0,3,3}};
constexpr Glyph blank = {3,{}};

const Glyph &standardGlyph(unsigned char letter)
{
    if (letter>='0' && letter<='9') return digits[letter-'0'];
    if (letter>='A' && letter<='Z') return letters[letter-'A'];
    switch (letter) {
    case '/': return slash;
    case ':': return colon;
    case '-': return dash;
    case '.': return dot;
    default: return blank;
    }
}

unsigned char uppercase(unsigned char letter)
{
    return letter>='a' && letter<='z' ? letter-('a'-'A') : letter;
}

const uint8_t *customGlyph(unsigned char letter, const FontOverrides *font)
{
    if (!font || letter<33 || letter>126) return nullptr;
    const uint8_t *glyph=font->columns[letter-32];
    return glyph[0]&0x80 ? glyph : nullptr;
}

void drawGlyph(ScreenFrame &frame, const Glyph &glyph, int x)
{
    for (int col=0; col<glyph.width; ++col) {
        if (x+col<0 || x+col>=ScreenWidth) continue;
        const unsigned bit=1u<<(glyph.width-1-col);
        for (unsigned row=0; row<8; ++row) {
            if (glyph.rows[row]&bit) frame.columns[x+col] |= 1u<<row;
        }
    }
}

constexpr int CustomWidth = 5;

void drawCustom(ScreenFrame &frame, const uint8_t *glyph, int x)
{
    // Legacy UART/NVS glyphs are 3x5. Sample at pixel centres in both axes.
    constexpr uint8_t sourceX[]={0,0,1,2,2};
    constexpr uint8_t sourceY[]={0,0,1,2,2,3,4,4};
    for (int col=0; col<CustomWidth; ++col) {
        const uint8_t bits=glyph[sourceX[col]];
        for (int row=0; row<8; ++row) if (bits&(1u<<sourceY[row])) frame.dot(x+col,row);
    }
}
}

void ScreenFrame::clockText(const char *label)
{
    constexpr unsigned positions[]={0,7,19,26};
    constexpr unsigned digitsInLabel[]={0,1,3,4};
    for (unsigned i=0; i<4; ++i) drawGlyph(*this,standardGlyph(label[digitsInLabel[i]]),positions[i]);
    if (label[2]==':') drawGlyph(*this,colon,15);
}

void ScreenFrame::scrollText(const char *value, uint64_t elapsedMs, uint8_t speed, const FontOverrides *font)
{
    if (!*value) return;
    int width=0;
    for (const char *p=value; *p; ++p) {
        const unsigned char letter=uppercase(*p);
        width+=(customGlyph(letter,font) ? CustomWidth : standardGlyph(letter).width)+Tracking;
    }
    const int period=width-Tracking+RepeatGap;
    const uint64_t pixels=elapsedMs*(2u+2u*speed)/1000;
    const int start=pixels<ScreenWidth ? ScreenWidth-static_cast<int>(pixels) :
        -static_cast<int>((pixels-ScreenWidth)%period);
    for (int run=start; run<ScreenWidth; run+=period) {
        int x=run;
        for (const char *p=value; *p && x<ScreenWidth; ++p) {
            const unsigned char letter=uppercase(*p);
            const uint8_t *custom=customGlyph(letter,font);
            if (custom) {
                drawCustom(*this,custom,x);
                x+=CustomWidth+Tracking;
            } else {
                const Glyph &glyph=standardGlyph(letter);
                drawGlyph(*this,glyph,x);
                x+=glyph.width+Tracking;
            }
        }
    }
}
