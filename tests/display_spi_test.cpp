#include "screen.h"
#include <driver/spi_master.h>
#include <array>
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <vector>

std::vector<std::array<uint8_t,8>> transactions;
static unsigned dummy;

int spi_bus_initialize(int host,const spi_bus_config_t *bus,int dma)
{
    assert(host==SPI3_HOST && dma==SPI_DMA_DISABLED);
    assert(bus->sclk_io_num==18 && bus->mosi_io_num==23);
    // GPIO19 is a keypad input. No MISO or auxiliary SPI lines may be attached.
    assert(bus->miso_io_num==-1 && bus->quadwp_io_num==-1 && bus->quadhd_io_num==-1);
    assert(bus->data4_io_num==-1 && bus->data5_io_num==-1 && bus->data6_io_num==-1 && bus->data7_io_num==-1);
    return ESP_OK;
}

int spi_bus_add_device(int host,const spi_device_interface_config_t *device,spi_device_handle_t *handle)
{
    assert(host==SPI3_HOST && device->spics_io_num==27 && device->clock_speed_hz==1000000);
    assert(device->mode==0 && device->flags==SPI_DEVICE_HALFDUPLEX && device->queue_size==1);
    *handle=&dummy;
    return ESP_OK;
}

int spi_bus_free(int) { assert(false); return 1; }
int spi_bus_remove_device(spi_device_handle_t) { assert(false); return 1; }

int spi_device_polling_transmit(spi_device_handle_t handle,spi_transaction_t *transaction)
{
    assert(handle==&dummy && transaction->length==64);
    std::array<uint8_t,8> bytes;
    memcpy(bytes.data(),transaction->tx_buffer,bytes.size());
    transactions.push_back(bytes);
    return ESP_OK;
}

int main()
{
    assert(screenBegin());
    assert(transactions.size()==12 && transactions.front()[0]==0x0c);
    transactions.clear();
    ScreenFrame frame;
    frame.dot(0,0);
    frame.dot(31,7);
    const Orientation orientation;
    screenShow(frame,orientation,5,true);
    assert(transactions.size()==4);
    const std::array<uint8_t,8> firstRow={1,128,1,0,1,0,1,0};
    const std::array<uint8_t,8> lastRow={8,0,8,0,8,0,8,1};
    assert(transactions[1]==firstRow && transactions[2]==lastRow && transactions[3][0]==0x0c);
    screenShow(frame,orientation,5,true);
    assert(transactions.size()==4);
    puts("PASS FC-16 write-only SPI owns only DIN, CLK and LOAD and writes complete rows");
}
