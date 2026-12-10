#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define DNS_NAME_CAP 254

bool dns_normalize(const char *input, char out[DNS_NAME_CAP]);
bool dns_rule_matches(const char *name, const char *rule, bool include_subdomains);
bool dns_decode_name(const uint8_t *packet, size_t length, size_t offset,
                     char out[DNS_NAME_CAP], size_t *consumed);


typedef struct {
    uint16_t id;
    uint16_t type;
    uint16_t class_code;
    size_t end;
    char name[DNS_NAME_CAP];
} dns_question_t;

bool dns_parse_question(const uint8_t *packet, size_t length, dns_question_t *question);
