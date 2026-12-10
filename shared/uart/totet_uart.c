#include "totet_uart.h"
#include <string.h>

enum { DELIMITER = 0x7e, ESCAPE = 0x7d, ESCAPE_MASK = 0x20, HEADER = 9, CRC_BYTES = 2 };

uint16_t totet_uart_crc16(const uint8_t *data, size_t length)
{
    uint16_t crc = 0xffff;
    for (size_t i = 0; i < length; ++i) {
        crc ^= (uint16_t)data[i] << 8;
        for (unsigned bit = 0; bit < 8; ++bit) {
            crc = (uint16_t)((crc << 1) ^ ((crc & 0x8000) ? 0x1021 : 0));
        }
    }
    return crc;
}

static bool valid_type(uint8_t type)
{
    return type >= TOTET_UART_HELLO && type <= TOTET_UART_DISPLAY_RENDER;
}

size_t totet_uart_encode(const totet_uart_frame_t *frame, uint8_t *wire, size_t capacity)
{
    if (capacity < 2 || !valid_type(frame->type) || frame->length > TOTET_UART_PAYLOAD_CAP || !frame->boot_id) {
        return 0;
    }
    uint8_t raw[TOTET_UART_RAW_CAP] = {
        TOTET_UART_VERSION, frame->type,
        frame->boot_id >> 24, frame->boot_id >> 16, frame->boot_id >> 8, frame->boot_id,
        frame->sequence >> 8, frame->sequence, frame->length,
    };
    memcpy(raw + HEADER, frame->payload, frame->length);
    const size_t payload_end = HEADER + frame->length;
    const uint16_t crc = totet_uart_crc16(raw, payload_end);
    raw[payload_end] = crc >> 8;
    raw[payload_end + 1] = crc;

    size_t offset = 0;
    wire[offset++] = DELIMITER;
    for (size_t i = 0; i < payload_end + CRC_BYTES; ++i) {
        uint8_t byte = raw[i];
        const bool escape = byte == DELIMITER || byte == ESCAPE;
        if (capacity - offset <= (escape ? 2u : 1u)) return 0;
        if (escape) {
            wire[offset++] = ESCAPE;
            byte ^= ESCAPE_MASK;
        }
        wire[offset++] = byte;
    }
    wire[offset++] = DELIMITER;
    return offset;
}

static bool decode(const uint8_t *raw, size_t size, totet_uart_frame_t *frame)
{
    if (size < HEADER + CRC_BYTES || raw[0] != TOTET_UART_VERSION || !valid_type(raw[1]) ||
        raw[8] > TOTET_UART_PAYLOAD_CAP || size != HEADER + (size_t)raw[8] + CRC_BYTES) return false;
    const uint16_t crc = ((uint16_t)raw[size - 2] << 8) | raw[size - 1];
    if (totet_uart_crc16(raw, size - CRC_BYTES) != crc) return false;

    const uint32_t boot_id = ((uint32_t)raw[2] << 24) | ((uint32_t)raw[3] << 16) |
                             ((uint32_t)raw[4] << 8) | raw[5];
    if (!boot_id) return false;
    *frame = (totet_uart_frame_t){.type = raw[1], .boot_id = boot_id, .length = raw[8],
                                  .sequence = ((uint16_t)raw[6] << 8) | raw[7]};
    memcpy(frame->payload, raw + HEADER, frame->length);
    return true;
}

totet_uart_result_t totet_uart_read(totet_uart_reader_t *reader, uint8_t byte, totet_uart_frame_t *frame)
{
    if (byte == DELIMITER) {
        totet_uart_result_t result = TOTET_UART_PENDING;
        if (reader->invalid || reader->escaped) result = TOTET_UART_BAD_FRAME;
        else if (reader->size) {
            result = decode(reader->raw, reader->size, frame) ? TOTET_UART_FRAME : TOTET_UART_BAD_FRAME;
        }
        reader->started = true;
        reader->size = 0;
        reader->escaped = reader->invalid = false;
        return result;
    }
    if (!reader->started || reader->invalid) return TOTET_UART_PENDING;
    if (reader->escaped) {
        reader->escaped = false;
        byte ^= ESCAPE_MASK;
        if (byte != DELIMITER && byte != ESCAPE) reader->invalid = true;
    } else if (byte == ESCAPE) {
        reader->escaped = true;
        return TOTET_UART_PENDING;
    }
    if (reader->size == sizeof(reader->raw)) reader->invalid = true;
    if (!reader->invalid) reader->raw[reader->size++] = byte;
    return TOTET_UART_PENDING;
}
