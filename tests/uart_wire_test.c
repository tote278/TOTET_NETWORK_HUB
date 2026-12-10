#include "totet_uart.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static totet_uart_result_t feed(totet_uart_reader_t *reader, const uint8_t *wire, size_t len,
                                totet_uart_frame_t *decoded)
{
    totet_uart_result_t result = TOTET_UART_PENDING;
    for (size_t i = 0; i < len; ++i) {
        totet_uart_result_t step = totet_uart_read(reader, wire[i], decoded);
        if (step != TOTET_UART_PENDING) result = step;
    }
    return result;
}

int main(void)
{
    const uint8_t text[] = "123456789";
    assert(totet_uart_crc16(text, sizeof(text) - 1) == 0x29b1);
    totet_uart_frame_t sent = {.type = TOTET_UART_SET_TEXT, .boot_id = 0x89abcdef, .sequence = 5,
                               .length = 3, .payload = {0x7e, 0x7d, 'A'}};
    uint8_t wire[TOTET_UART_WIRE_CAP];
    size_t length = totet_uart_encode(&sent, wire, sizeof(wire));
    assert(length == 18 && wire[0] == 0x7e && wire[length - 1] == 0x7e);
    assert(totet_uart_encode(&sent, wire, length - 1) == 0);
    length = totet_uart_encode(&sent, wire, sizeof(wire));
    totet_uart_reader_t reader = {0};
    totet_uart_frame_t decoded = {0};
    const uint8_t noise[] = {0xaa, 0x01};
    assert(feed(&reader, noise, sizeof(noise), &decoded) == TOTET_UART_PENDING);
    assert(feed(&reader, wire, length - 1, &decoded) == TOTET_UART_PENDING);
    assert(totet_uart_read(&reader, wire[length - 1], &decoded) == TOTET_UART_FRAME);
    assert(decoded.type == sent.type && decoded.boot_id == sent.boot_id && decoded.sequence == sent.sequence);
    assert(decoded.length == sent.length && memcmp(decoded.payload, sent.payload, sent.length) == 0);

    wire[4] ^= 1;
    assert(feed(&reader, wire, length, &decoded) == TOTET_UART_BAD_FRAME);
    wire[4] ^= 1;
    for (size_t i = 0; i < TOTET_UART_WIRE_CAP; ++i) (void)totet_uart_read(&reader, 'A', &decoded);
    assert(totet_uart_read(&reader, 0x7e, &decoded) == TOTET_UART_BAD_FRAME);
    assert(feed(&reader, wire, length, &decoded) == TOTET_UART_FRAME);

    totet_uart_frame_t invalid = sent;
    invalid.type = 0xff;
    assert(totet_uart_encode(&invalid, wire, sizeof(wire)) == 0);
    invalid.type = sent.type;
    invalid.length = TOTET_UART_PAYLOAD_CAP + 1;
    assert(totet_uart_encode(&invalid, wire, sizeof(wire)) == 0);

    sent.length = TOTET_UART_PAYLOAD_CAP;
    memset(sent.payload, 0x7e, sent.length);
    length = totet_uart_encode(&sent, wire, sizeof(wire));
    assert(length > 2 * sent.length && length <= sizeof(wire));
    assert(feed(&reader, wire, length, &decoded) == TOTET_UART_FRAME);
    assert(decoded.length == sent.length && memcmp(decoded.payload, sent.payload, sent.length) == 0);
    puts("PASS UART CRC, escaping, incremental framing, size limits, and resynchronization");
}
