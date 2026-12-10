#pragma once
#include <stddef.h>

enum { SPI3_HOST=2, SPI_DMA_DISABLED=0, SPI_DEVICE_HALFDUPLEX=16, ESP_OK=0 };
using spi_device_handle_t = void *;

struct spi_bus_config_t {
    int mosi_io_num, miso_io_num, sclk_io_num, quadwp_io_num, quadhd_io_num;
    int data4_io_num, data5_io_num, data6_io_num, data7_io_num, max_transfer_sz;
};
struct spi_device_interface_config_t {
    int mode, clock_speed_hz, spics_io_num, queue_size, flags;
};
struct spi_transaction_t {
    size_t length;
    const void *tx_buffer;
};

int spi_bus_initialize(int host, const spi_bus_config_t *bus, int dma);
int spi_bus_add_device(int host, const spi_device_interface_config_t *device, spi_device_handle_t *handle);
int spi_bus_free(int host);
int spi_bus_remove_device(spi_device_handle_t handle);
int spi_device_polling_transmit(spi_device_handle_t handle, spi_transaction_t *transaction);
