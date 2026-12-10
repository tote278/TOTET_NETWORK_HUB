#include "screen.h"
#include "display_link.h"
#include <driver/spi_master.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

namespace {
constexpr int Din = 23, Clock = 18, Select = 27;
spi_device_handle_t device;

bool sendDigit(uint8_t address, const uint8_t (&values)[4])
{
    uint8_t words[8];
    // The first word in each transfer propagates to the far end of the chain.
    for (unsigned i = 0; i < 4; ++i) {
        words[2*i] = address;
        words[2*i+1] = values[3-i];
    }
    spi_transaction_t transfer = {};
    transfer.length = sizeof(words)*8;
    transfer.tx_buffer = words;
    return spi_device_polling_transmit(device,&transfer)==ESP_OK;
}

bool broadcast(uint8_t address, uint8_t value)
{
    const uint8_t values[] = {value, value, value, value};
    return sendDigit(address, values);
}
}

bool screenBegin()
{
    // Arduino SPIClass interprets -1 MISO as its default GPIO19 on this ESP32.
    // The ESP-IDF write-only bus leaves that keypad column and auxiliary pins alone.
    spi_bus_config_t bus = {};
    bus.mosi_io_num=Din; bus.sclk_io_num=Clock;
    bus.miso_io_num=bus.quadwp_io_num=bus.quadhd_io_num=-1;
    bus.data4_io_num=bus.data5_io_num=bus.data6_io_num=bus.data7_io_num=-1;
    bus.max_transfer_sz=8;
    if (spi_bus_initialize(SPI3_HOST,&bus,SPI_DMA_DISABLED)!=ESP_OK) return false;
    spi_device_interface_config_t config = {};
    config.clock_speed_hz=1000000;
    config.spics_io_num=Select;
    config.queue_size=1;
    config.flags=SPI_DEVICE_HALFDUPLEX;
    if (spi_bus_add_device(SPI3_HOST,&config,&device)!=ESP_OK) {
        spi_bus_free(SPI3_HOST);
        return false;
    }
    bool ready=broadcast(0x0c,0) && broadcast(0x0f,0) && broadcast(0x09,0) && broadcast(0x0b,7);
    for (uint8_t digit=1; ready && digit<=8; ++digit) ready=broadcast(digit,0);
    if (!ready) {
        spi_bus_remove_device(device);
        spi_bus_free(SPI3_HOST);
        device=nullptr;
    }
    return ready;
}

void screenShow(const ScreenFrame &frame, const Orientation &orientation, uint8_t brightness, bool power)
{
    if (!device) return;
    static uint8_t lastBrightness = 0xff, lastPower = 0xff;
    static uint8_t previous[8][4] = {};
    uint8_t digits[8][4];
    mapDigits(frame, orientation, digits);
    if (lastBrightness == brightness && lastPower == power &&
        (!power || !memcmp(previous, digits, sizeof(digits)))) return;

    if (lastBrightness != brightness && broadcast(0x0a,brightness)) lastBrightness=brightness;
    if (power) {
        for (uint8_t row = 0; row < 8; ++row) {
            if (memcmp(previous[row],digits[row],sizeof(digits[row])) && sendDigit(row+1,digits[row]))
                memcpy(previous[row],digits[row],sizeof(digits[row]));
        }
    }
    if (lastPower != power && broadcast(0x0c,power)) lastPower=power;
}

void renderEffect(ScreenFrame &s,uint8_t mode,uint32_t tick)
{
    if (mode==DISPLAY_AUTO) mode=DISPLAY_SINE+(tick/100)%6;
    switch (mode) {
    case DISPLAY_SINE:
        for (int x=0;x<32;++x) { s.dot(x,3+(int)(3*sinf((x+(tick%96))*.35f))); s.dot(x,4+(int)(2*sinf((x-(int)(tick%96))*.28f))); }
        break;
    case DISPLAY_RAIN:
        for (int x=0;x<32;x+=3) s.dot(x,(x*x+tick*(1+x%3))&7);
        break;
    case DISPLAY_EQ:
    case DISPLAY_FIRE:
        for (int x=0;x<32;++x) for (int y=7;y>7-(int)((x*27+tick*(x%5+1))%8);--y) s.dot(x,y);
        break;
    case DISPLAY_SNAKE:
        for (unsigned i=0;i<8;++i) { const unsigned p=(tick+256-i)%256; s.dot((p/32)&1 ? 31-p%32:p%32,p/32); }
        break;
    case DISPLAY_STARS:
        for (int n=0;n<14;++n) s.dot((n*23+tick)%32,(n*n)%8);
        break;
    case DISPLAY_HEART:
        { constexpr uint8_t heart[]={0x0c,0x1e,0x3e,0x7c,0x7c,0x3e,0x1e,0x0c};
          for (unsigned x=0;x<8;++x) s.columns[x+12]=heart[x] >> ((tick/8)&1); }
        break;
    case DISPLAY_BOUNCE: s.dot(1+abs((int)(tick%58)-29),abs((int)(tick%14)-7)); break;
    case DISPLAY_LOADING:
        for (unsigned x=0;x<tick%33;++x) { s.dot(x,3); s.dot(x,4); }
        break;
    default: break;
    }
}
