#include "dns_core.h"
#include <string.h>

static char lower(uint8_t byte)
{
    return (char)((byte >= 'A' && byte <= 'Z') ? byte + ('a' - 'A') : byte);
}

static bool label_valid(const char *label, size_t len)
{
    if (len == 0 || len > 63 || label[0] == '-' || label[len - 1] == '-') {
        return false;
    }
    for (size_t i = 0; i < len; ++i) {
        char c = lower((uint8_t)label[i]);
        if (!(c == '-' || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'))) {
            return false;
        }
    }
    return true;
}

static bool space(char c)
{
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

bool dns_normalize(const char *input, char out[DNS_NAME_CAP])
{
    while (space(*input)) {
        ++input;
    }
    size_t len = strlen(input);
    while (len > 0 && space(input[len - 1])) {
        --len;
    }
    if (len > 0 && input[len - 1] == '.') {
        --len;
    }
    if (len == 0 || len >= DNS_NAME_CAP) {
        return false;
    }
    size_t start = 0;
    for (size_t i = 0; i <= len; ++i) {
        if (i == len || input[i] == '.') {
            if (!label_valid(input + start, i - start)) {
                return false;
            }
            start = i + 1;
        }
    }
    for (size_t i = 0; i < len; ++i) {
        out[i] = lower((uint8_t)input[i]);
    }
    out[len] = '\0';
    return true;
}

bool dns_rule_matches(const char *name, const char *rule, bool include_subdomains)
{
    if (strcmp(name, rule) == 0) {
        return true;
    }
    size_t name_len = strlen(name);
    size_t rule_len = strlen(rule);
    return include_subdomains && rule_len > 0 && name_len > rule_len &&
           name[name_len - rule_len - 1] == '.' && strcmp(name + name_len - rule_len, rule) == 0;
}

bool dns_decode_name(const uint8_t *packet, size_t length, size_t offset,
                     char out[DNS_NAME_CAP], size_t *consumed)
{
    size_t cursor = offset;
    size_t bound = length;
    size_t output = 0;
    unsigned jumps = 0;
    *consumed = 0;
    while (cursor < bound) {
        const uint8_t count = packet[cursor++];
        if ((count & 0xc0) == 0xc0) {
            if (cursor >= bound || ++jumps > 32) {
                return false;
            }
            size_t previous = ((size_t)(count & 0x3f) << 8) | packet[cursor++];
            const size_t pointer = cursor - 2;
            if (previous >= pointer) {
                return false;
            }
            if (jumps == 1) {
                *consumed = cursor - offset;
            }
            bound = pointer;
            cursor = previous;
            continue;
        }
        if (count == 0) {
            if (jumps == 0) {
                *consumed = cursor - offset;
            }
            out[output] = '\0';
            return true;
        }
        if (count > 63 || count > bound - cursor ||
            output + (output != 0) + count >= DNS_NAME_CAP) {
            return false;
        }
        if (output) {
            out[output++] = '.';
        }
        for (uint8_t i = 0; i < count; ++i) {
            char byte = lower(packet[cursor++]);
            if (!((byte >= 'a' && byte <= 'z') || (byte >= '0' && byte <= '9') ||
                  byte == '-' || byte == '_' || byte == '*')) return false;
            out[output++] = byte;
        }
    }
    return false;
}


static uint16_t read_u16(const uint8_t *packet)
{
    return (uint16_t)((uint16_t)packet[0] << 8 | packet[1]);
}

bool dns_parse_question(const uint8_t *packet, size_t length, dns_question_t *question)
{
    const size_t header = 12;
    // Standard query, untruncated, with one question and no answer or authority RRs.
    if (length < header || (packet[2] & 0xFA) || read_u16(packet + 4) != 1 ||
        read_u16(packet + 6) != 0 || read_u16(packet + 8) != 0) {
        return false;
    }
    size_t name_len;
    // A first-question name has no earlier names to refer to. Restrict the decoder
    // to the DNS body here; it also supports compression when called on later names.
    if (!dns_decode_name(packet + header, length - header, 0, question->name, &name_len) ||
        length - header - name_len < 4) {
        return false;
    }
    const uint8_t *tail = packet + header + name_len;
    question->id = read_u16(packet);
    question->type = read_u16(tail);
    question->class_code = read_u16(tail + 2);
    question->end = header + name_len + 4;
    return true;
}
