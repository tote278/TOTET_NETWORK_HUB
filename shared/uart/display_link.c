#include "display_link.h"
#include <string.h>

bool display_hello(display_replay_t *link, uint32_t boot, uint8_t role, uint8_t expected)
{
    if (!boot || role != expected) return false;
    if (link->peer != boot) *link = (display_replay_t){.peer=boot};
    return true;
}

display_accept_t display_accept(display_replay_t *link, uint32_t boot, uint16_t sequence)
{
    if (!boot || boot != link->peer) return DISPLAY_REJECT;
    const uint16_t delta = (uint16_t)(sequence - link->sequence);
    if (link->seen && delta == 0) return DISPLAY_DUPLICATE;
    if (link->seen && delta >= 0x8000) return DISPLAY_REJECT;
    link->sequence = sequence;
    link->seen = true;
    return DISPLAY_NEW;
}

bool display_apply(display_settings_t *settings, uint8_t type, const uint8_t *data, size_t length)
{
    if (type == TOTET_UART_SET_TEXT) {
        if (length > DISPLAY_TEXT_CAP) return false;
        for (size_t n = 0; n < length; ++n) if (data[n] < 32 || data[n] > 126) return false;
        if (strlen(settings->text) != length || memcmp(settings->text,data,length)) {
            memcpy(settings->text,data,length);
            settings->text[length] = 0;
            ++settings->revision;
        }
        return true;
    }
    if (length != 1) return false;
    uint8_t *field;
    switch (type) {
    case TOTET_UART_SET_MODE: if (*data >= DISPLAY_MODE_COUNT) return false; field=&settings->mode; break;
    case TOTET_UART_SET_BRIGHTNESS: if (*data > 15) return false; field=&settings->brightness; break;
    case TOTET_UART_SET_SPEED: if (!*data || *data > 10) return false; field=&settings->speed; break;
    case TOTET_UART_SET_POWER: if (*data > 1) return false; field=&settings->power; break;
    default: return false;
    }
    if (*field != *data) { *field = *data; ++settings->revision; }
    return true;
}

bool display_key(display_settings_t *settings, char key)
{
    const uint32_t before = settings->revision;
    uint8_t type = TOTET_UART_SET_MODE, value;
    if (key >= '1' && key <= '9') value = (uint8_t)(key - '1');
    else switch (key) {
    case 'A': value = DISPLAY_AUTO; break;
    case '*': value = DISPLAY_ADDRESS; break;
    case '0': value = DISPLAY_STOPWATCH; break;
    case 'B': type = TOTET_UART_SET_BRIGHTNESS; value = settings->brightness < 15 ? settings->brightness + 1 : 15; break;
    case 'C': type = TOTET_UART_SET_BRIGHTNESS; value = settings->brightness ? settings->brightness - 1 : 0; break;
    case 'D': type = TOTET_UART_SET_SPEED; value = settings->speed % 10 + 1; break;
    case '#': type = TOTET_UART_SET_POWER; value = !settings->power; break;
    default: return false;
    }
    (void)display_apply(settings,type,&value,1);
    return before != settings->revision;
}

static bool valid_mapping(const uint8_t *data)
{
    for (size_t i=0;i<16;++i) if (data[i]>=DISPLAY_MODE_COUNT && data[i]!=255) return false;
    return true;
}

bool display_validate_orientation(const uint8_t *b)
{
    if (b[0]>3 || b[1]>1 || b[6]<10 || b[6]>60) return false;
    unsigned used=0;
    for (unsigned i=2;i<6;++i) {
        if (b[i]>3 || (used & (1u<<b[i]))) return false;
        used |= 1u<<b[i];
    }
    return true;
}

bool display_validate_config(const uint8_t *data,size_t length)
{
    if (length<5) return false;
    switch (data[0]) {
    case 1: return length==21 && valid_mapping(data+5);
    case 2: return length==37;
    case 3: {
        if (length<57 || length>57+DISPLAY_TEXT_CAP || data[5]>=DISPLAY_MODE_COUNT ||
            data[6]>15 || !data[7] || data[7]>10 || data[8]>1 || !valid_mapping(data+9)) return false;
        display_settings_t probe={0};
        return display_apply(&probe,TOTET_UART_SET_TEXT,data+57,length-57);
    }
    case 4: return length>=6 && data[5] && data[5]<=DISPLAY_FRAME_CAP && length==6+32u*data[5];
    case DISPLAY_STUDIO_SETTINGS: return length==12 && display_validate_orientation(data+5);
    case DISPLAY_STUDIO_DIAGNOSTIC: return length==6 && data[5]<=6;
    case DISPLAY_STUDIO_GLYPH:
        return length==10 && data[5]>=33 && data[5]<=126 && !(data[5]>='a' && data[5]<='z') &&
            data[6]<=1 && data[7]<=31 && data[8]<=31 && data[9]<=31;
    case DISPLAY_STUDIO_TIMELINE:
        if (length<6 || !data[5] || data[5]>DISPLAY_FRAME_CAP || length!=6+34u*data[5]) return false;
        for (size_t i=6;i<length;i+=34) {
            const unsigned duration=(unsigned)data[i]<<8 | data[i+1];
            if (duration<DISPLAY_MIN_DURATION || duration>DISPLAY_MAX_DURATION) return false;
        }
        return true;
    default: return false;
    }
}

uint32_t display_read_u32(const uint8_t *b)
{
    return (uint32_t)b[0] << 24 | (uint32_t)b[1] << 16 | (uint32_t)b[2] << 8 | b[3];
}

void display_write_u32(uint8_t *b, uint32_t value)
{
    for (unsigned i = 0; i < 4; ++i) b[i] = (uint8_t)(value >> (24 - 8*i));
}
