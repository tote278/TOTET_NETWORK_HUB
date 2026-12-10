#include "local_command.h"
#include <cassert>
#include <cstdio>
#include <cstring>

int main()
{
    LocalCommand result{};
    const auto accept=[&](const char *text) { return localCommandParse(text,strlen(text),result); };
    assert(accept("view 5") && result.kind==LocalAction::View && result.value==5);
    assert(accept("game 8 3") && result.kind==LocalAction::Game && result.value==8 && result.level==3);
    assert(accept("key 4") && result.kind==LocalAction::Key && result.value=='4');
    assert(accept("menu") && result.kind==LocalAction::Menu);
    assert(accept("exit") && result.kind==LocalAction::Exit);
    assert(!accept("view 6") && !accept("game 9 1") && !accept("game 2 0"));
    assert(!accept("game 0 2\n") && !accept("key X") && !accept("exit "));
    assert(!localCommandParse("exit\0x",6,result));
    assert(localApPasswordValid("Example-pass-123") && !localApPasswordValid("short"));
    assert(!localApPasswordValid("contains a space"));
    uint32_t pin=0;
    assert(localPairingPin("518020",pin) && pin==518020);
    assert(!localPairingPin("1000000",pin) && !localPairingPin("000000",pin));
    assert(!localPairingPin("123456",pin) && !localPairingPin("654321",pin));
    puts("PASS local dashboard and BLE command bounds, password and pairing rules");
}
