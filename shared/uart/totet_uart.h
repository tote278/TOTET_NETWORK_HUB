#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    TOTET_UART_VERSION = 1,
    TOTET_UART_PAYLOAD_CAP = 128,
    TOTET_UART_RAW_CAP = 11 + TOTET_UART_PAYLOAD_CAP,
    TOTET_UART_WIRE_CAP = 2 + 2 * TOTET_UART_RAW_CAP,
};

typedef enum {
    TOTET_UART_HELLO = 1, TOTET_UART_DEVICE_INFO, TOTET_UART_HEARTBEAT, TOTET_UART_GET_STATE,
    TOTET_UART_STATE_REPORT, TOTET_UART_SET_MODE, TOTET_UART_SET_TEXT, TOTET_UART_SET_BRIGHTNESS,
    TOTET_UART_SET_SPEED, TOTET_UART_SET_POWER, TOTET_UART_TIME_SYNC, TOTET_UART_DNS_STATS,
    TOTET_UART_KEY_EVENT, TOTET_UART_CONFIG_UPDATE, TOTET_UART_ACK, TOTET_UART_NACK, TOTET_UART_ERROR,
    TOTET_UART_DISPLAY_RENDER,
    TOTET_UART_IOT_REQUEST, TOTET_UART_IOT_SAMPLE, TOTET_UART_GAME_COMMAND,
    TOTET_UART_IOT_CONFIG,
} totet_uart_type_t;

typedef struct {
    uint32_t boot_id;
    uint16_t sequence;
    uint8_t type, length;
    uint8_t payload[TOTET_UART_PAYLOAD_CAP];
} totet_uart_frame_t;

typedef struct {
    size_t size;
    bool started, escaped, invalid;
    uint8_t raw[TOTET_UART_RAW_CAP];
} totet_uart_reader_t;

typedef enum { TOTET_UART_PENDING, TOTET_UART_FRAME, TOTET_UART_BAD_FRAME } totet_uart_result_t;

uint16_t totet_uart_crc16(const uint8_t *data, size_t length);
size_t totet_uart_encode(const totet_uart_frame_t *frame, uint8_t *wire, size_t capacity);
totet_uart_result_t totet_uart_read(totet_uart_reader_t *reader, uint8_t byte, totet_uart_frame_t *frame);
