#include <assert.h>
#include <string.h>
#include "dns_core.h"

int main(void)
{
    char output[DNS_NAME_CAP];
    assert(dns_normalize(" eXample.TEST. ", output));
    assert(strcmp(output, "example.test") == 0);
    assert(!dns_normalize("a..test", output));
    assert(!dns_normalize("-a.test", output));
    assert(!dns_normalize("a.*.test", output));
    assert(dns_rule_matches("api.example.test", "example.test", true));
    assert(!dns_rule_matches("badexample.test", "example.test", true));
    assert(!dns_rule_matches("api.example.test", "example.test", false));

    const uint8_t packet[] = {3, 'w', 'w', 'w', 4, 't', 'e', 's', 't', 0, 1, 'x', 0xc0, 0};
    size_t consumed = 0;
    assert(dns_decode_name(packet, sizeof(packet), 10, output, &consumed));
    assert(consumed == 4 && strcmp(output, "x.www.test") == 0);
    const uint8_t cycle[] = {0xc0, 0};
    const uint8_t truncated[] = {3, 'w'};
    const uint8_t future[] = {0xc0, 2, 0};
    assert(!dns_decode_name(cycle, sizeof(cycle), 0, output, &consumed));
    assert(!dns_decode_name(truncated, sizeof(truncated), 0, output, &consumed));
    assert(!dns_decode_name(future, sizeof(future), 0, output, &consumed));
    const uint8_t query[] = {0x13, 0x37, 1, 0, 0, 1, 0, 0, 0, 0, 0, 0,
                             3, 'W', 'W', 'W', 4, 't', 'e', 's', 't', 0, 0, 28, 0, 1};
    dns_question_t question;
    assert(dns_parse_question(query, sizeof(query), &question));
    assert(question.id == 0x1337 && question.type == 28 && question.class_code == 1);
    assert(question.end == sizeof(query) && strcmp(question.name, "www.test") == 0);
    assert(!dns_parse_question(query, sizeof(query) - 1, &question));
    uint8_t invalid[sizeof(query)];
    memcpy(invalid, query, sizeof(query));
    invalid[2] |= 0x80;
    assert(!dns_parse_question(invalid, sizeof(invalid), &question));
    invalid[2] = 3;
    assert(!dns_parse_question(invalid, sizeof(invalid), &question));
    invalid[2] = 1;
    invalid[5] = 2;
    assert(!dns_parse_question(invalid, sizeof(invalid), &question));
    return 0;
}

