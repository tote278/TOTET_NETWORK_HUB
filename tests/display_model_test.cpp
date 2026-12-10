#include "display_model.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void checkFullHeightFont()
{
    // A clock always keeps the same digit coordinates, including when the colon is off.
    ScreenFrame clock, blink;
    clock.clockText("08:42");
    blink.clockText("08 42");
    assert(clock.columns[0] && clock.columns[31]);
    for (int x=0;x<32;++x) {
        if (x==15 || x==16) assert(clock.columns[x]==0x66 && blink.columns[x]==0);
        else assert(clock.columns[x]==blink.columns[x]);
    }
    const int positions[]={0,7,19,26};
    for (int start : positions) {
        uint8_t rows=0;
        for (int i=0;i<6;++i) rows |= clock.columns[start+i];
        assert(rows==0xff);
    }
    for (char c : "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ") {
        if (!c) break;
        char value[]={c,0};
        ScreenFrame frame;
        frame.scrollText(value,3200,4);
        uint8_t rows=0;
        for (int i=0;i<(c<='9' ? 6 : 5);++i) rows |= frame.columns[i];
        assert(rows==0xff);
    }

    ScreenFrame dateAtLeft, nextDateAtLeft, entering, moved, beforeWrap, wrapped;
    dateAtLeft.scrollText("10/12/2026",3200,4);
    nextDateAtLeft.scrollText("10/12/2026",10500,4); // 67 px content + 6 px gap.
    assert(!memcmp(dateAtLeft.columns,nextDateAtLeft.columns,32));
    assert(dateAtLeft.columns[0] && dateAtLeft.columns[32-1]);
    entering.scrollText("TOTET",100,4);
    moved.scrollText("TOTET",200,4);
    assert(entering.columns[30]==0 && entering.columns[31]);
    assert(moved.columns[30]==entering.columns[31]);
    beforeWrap.scrollText("TOTET",6600,4);
    wrapped.scrollText("TOTET",6700,4);
    assert(!memcmp(beforeWrap.columns+1,wrapped.columns,31));

    FontOverrides overrides;
    overrides.columns['A'-32][0]=0x91;
    overrides.columns['A'-32][2]=17;
    ScreenFrame custom;
    custom.scrollText("a",3200,4,&overrides);
    assert(custom.columns[0]==0xc3 && custom.columns[1]==0xc3 && custom.columns[2]==0);
    assert(custom.columns[3]==0xc3 && custom.columns[4]==0xc3);
    ScreenFrame empty;
    empty.scrollText("",1000,4);
    for (uint8_t column:empty.columns) assert(!column);
}

int main()
{
    checkFullHeightFont();
    ScreenFrame frame;
    frame.text("A/1", -4);
    assert(frame.columns[0] == 48 && frame.columns[1] == 8 && frame.columns[2] == 6);
    assert(frame.columns[4] == 4 && frame.columns[5] == 62 && frame.columns[6] == 32);
    FontOverrides font;
    const uint8_t glyph[3] = {0x81, 2, 4};
    memcpy(font.columns['A'-32], glyph, 3);
    frame.text("a", 4, &font);
    assert(frame.columns[4] == 2 && frame.columns[5] == 4 && frame.columns[6] == 8);

    const Orientation fc16;
    assert(fc16.valid());
    ScreenFrame corners;
    corners.dot(0, 0); corners.dot(31, 7); corners.dot(-1, 1); corners.dot(32, 1);
    uint8_t digits[8][4];
    mapDigits(corners, fc16, digits);
    assert(digits[0][3] == 0x80 && digits[7][0] == 1 && digits[0][0] == 0);
    Orientation rotated;
    rotated.rotation=1; rotated.mirror=1;
    mapDigits(corners, rotated, digits);
    assert(digits[7][3] == 1 && digits[0][0] == 0x80);
    rotated.order[1]=rotated.order[0];
    assert(!rotated.valid());
    for (uint8_t turn=0; turn<4; ++turn) {
        Orientation orientation;
        orientation.rotation=turn;
        orientation.order[0]=0; orientation.order[3]=3;
        assert(orientation.valid());
        mapDigits(corners,orientation,digits);
        const unsigned rows[]={0,0,7,7};
        const uint8_t masks[]={128,1,1,128};
        assert(digits[rows[turn]][0]==masks[turn]);
        assert(digits[7-rows[turn]][3]==masks[(turn+2)%4]);
    }

    ClockState clock;
    char label[11];
    assert(!clock.sync(1500, 50));
    assert(!clock.sync(4102444800u, 60));
    assert(!clock.labels(100, label));
    assert(clock.sync(1709225999u, 100)); // 2024-02-29 23:59:59 UTC+7
    assert(clock.labels(100, label) && !strcmp(label,"29/02/2024"));
    assert(clock.labels(1100, label) && !strcmp(label,"01/03/2024"));
    assert(clock.labels(100, label,false) && !strcmp(label,"23 59"));
    assert(clock.labels(1100, label,false) && !strcmp(label,"00:00"));
    assert(clock.sync(1709226000u, 1600));
    assert(clock.utc(2100) == 1709226001u && clock.age(2100) == 500);
    assert(clock.labels(86402100, label) && !strcmp(label,"02/03/2024"));
    assert(clock.sync(1709226101u, 86402100));
    assert(clock.utc(86403100) == 1709226102u);
    ClockState crossing2038;
    assert(crossing2038.sync(2208963599u, 5000000000ULL));
    assert(crossing2038.labels(5000000000ULL, label) && !strcmp(label,"31/12/2039"));
    assert(crossing2038.labels(5000001000ULL, label) && !strcmp(label,"01/01/2040"));

    assert(scrollX(0,20,4)==32 && scrollX(1000,20,4)==22);
    assert(scrollX(5100,20,4)==-19 && scrollX(5200,20,4)==32);
    ModeTimer timer;
    assert(timer.elapsed(2,1000)==0 && timer.elapsed(2,1325)==325);
    assert(timer.elapsed(1,1326)==0 && timer.elapsed(1,1380)==54);
    const uint16_t durations[]={120, 530, 250};
    assert(timelineFrame(119, durations, 3)==0 && timelineFrame(120, durations, 3)==1);
    assert(timelineFrame(649, durations, 3)==1 && timelineFrame(650, durations, 3)==2);
    assert(timelineFrame(900, durations, 3)==0 && timelineFrame(33, durations, 0)==0);
    assert(diagnosticFrame(1,1500).columns[31]==128);
    assert(diagnosticFrame(2,1400).columns[16]==128);
    assert(diagnosticFrame(3,6200).columns[31]==255);
    assert(diagnosticFrame(4,0).columns[3]==62);
    assert(diagnosticFrame(5,0).columns[8]==60 && diagnosticFrame(6,0).columns[6]==2);
    puts("PASS display font, mapping, UTC+7, scrolling, timing, playlist and diagnostic frames");
}
