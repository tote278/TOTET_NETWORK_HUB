#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "http_authority.h"

static void check(const char *input, const char *expected)
{
    char authority[80];
    strcpy(authority, input);
    http_strip_default_port(authority);
    assert(strcmp(authority, expected) == 0);
}

int main(void)
{
    check("192.168.1.109", "192.168.1.109");
    check("192.168.1.109:80", "192.168.1.109");
    check("192.168.4.1:80", "192.168.4.1");
    check("192.168.1.109:8080", "192.168.1.109:8080");
    check("192.168.1.109:080", "192.168.1.109:080");
    check("192.168.1.109:80:80", "192.168.1.109:80");
    check("192.168.1.109:80/path", "192.168.1.109:80/path");
    check("192.168.1.109:80 ", "192.168.1.109:80 ");
    check("", "");
    puts("PASS HTTP Host and Origin default-port normalization");
}
