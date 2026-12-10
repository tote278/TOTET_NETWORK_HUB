#include "iot_link.h"
#include "display_link.h"
#include <string.h>

static bool valid_iot_sample(const iot_sample_t *s)
{
    if (s->enabled>15 || (s->valid & ~s->enabled) || s->direction>IOT_LEFT ||
        s->button_event>7 || s->color_calibrated>1 || s->humidity_tenths>1000 ||
        s->temperature_tenths < -400 || s->temperature_tenths>800 || s->raw_x>4095 || s->raw_y>4095 ||
        s->x < -1000 || s->x>1000 || s->y < -1000 || s->y>1000 ||
        s->game_state>5 || s->game_kind>1 || s->game_score>253 || s->game_high[0]>253 || s->game_high[1]>253) return false;
    for (unsigned i=0;i<3;++i) {
        if (s->state[i]>IOT_ERROR || ((s->enabled&(1u<<i))==0)!=(s->state[i]==IOT_DISABLED)) return false;
        if ((s->valid&(1u<<i)) && s->state[i]!=IOT_READY) return false;
    }
    return true;
}

static void write16(uint8_t *b, uint16_t n) { b[0]=n>>8; b[1]=n; }
static uint16_t read16(const uint8_t *b) { return (uint16_t)b[0]<<8 | b[1]; }
static int16_t signed16(const uint8_t *b)
{
    const uint16_t wire=read16(b);
    return wire>INT16_MAX ? (int32_t)wire-65536 : wire;
}

bool iot_sample_encode(const iot_sample_t *s, uint8_t *b)
{
    if (!valid_iot_sample(s)) return false;
    b[0]=IOT_SAMPLE_VERSION; b[1]=s->enabled; b[2]=s->valid;
    memcpy(b+3,s->state,3); memcpy(b+6,s->errors,3);
    write16(b+9,s->raw_x); write16(b+11,s->raw_y);
    write16(b+13,s->x); write16(b+15,s->y);
    b[17]=s->direction; b[18]=s->button_sequence; b[19]=s->button_event;
    write16(b+20,s->temperature_tenths); write16(b+22,s->humidity_tenths);
    write16(b+24,s->environment_age_ms); write16(b+26,s->color_age_ms);
    for (unsigned i=0;i<4;++i) display_write_u32(b+28+4*i,s->hz[i]);
    memcpy(b+44,s->rgb,3); b[47]=s->color_calibrated;
    display_write_u32(b+48,s->environment_uptime_ms);
    b[52]=s->game_state; b[53]=s->game_kind; b[54]=s->game_score;
    memcpy(b+55,s->game_high,2);
    return true;
}

bool iot_sample_decode(const uint8_t *b, size_t size, iot_sample_t *s)
{
    if (size!=IOT_SAMPLE_BYTES || b[0]!=IOT_SAMPLE_VERSION) return false;
    iot_sample_t item={.enabled=b[1],.valid=b[2],.raw_x=read16(b+9),.raw_y=read16(b+11),
        .x=signed16(b+13),.y=signed16(b+15),.direction=b[17],.button_sequence=b[18],.button_event=b[19],
        .temperature_tenths=signed16(b+20),.humidity_tenths=read16(b+22),
        .environment_age_ms=read16(b+24),.color_age_ms=read16(b+26),.color_calibrated=b[47]};
    memcpy(item.state,b+3,3); memcpy(item.errors,b+6,3);
    for (unsigned i=0;i<4;++i) item.hz[i]=display_read_u32(b+28+4*i);
    memcpy(item.rgb,b+44,3);
    item.environment_uptime_ms=display_read_u32(b+48);
    item.game_state=b[52]; item.game_kind=b[53]; item.game_score=b[54];
    memcpy(item.game_high,b+55,2);
    if (!valid_iot_sample(&item)) return false;
    *s=item;
    return true;
}

bool iot_game_command_valid(const uint8_t *b, size_t size)
{
    if (size!=2 || b[0]>IOT_GAME_PAUSE) return false;
    if (b[0]==IOT_GAME_TRAIL || b[0]==IOT_GAME_LOOP) return b[1]>=1 && b[1]<=3;
    return b[1]==0;
}
