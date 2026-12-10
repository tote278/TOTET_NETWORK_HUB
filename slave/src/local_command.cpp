#include "local_command.h"
#include <string.h>

bool localCommandParse(const char *text,size_t size,LocalCommand &out)
{
    if (!text || !size || size>LocalCommandCap || memchr(text,0,size)) return false;
    if (size==6 && !memcmp(text,"view ",5) && text[5]>='0' && text[5]<='5') {
        out={LocalAction::View,static_cast<uint8_t>(text[5]-'0'),0};
    } else if (size==8 && !memcmp(text,"game ",5) && text[5]>='0' && text[5]<='8' &&
               text[6]==' ' && text[7]>='1' && text[7]<='3') {
        out={LocalAction::Game,static_cast<uint8_t>(text[5]-'0'),static_cast<uint8_t>(text[7]-'0')};
    } else if (size==5 && !memcmp(text,"key ",4) && strchr("24568AC0#",text[4])) {
        out={LocalAction::Key,static_cast<uint8_t>(text[4]),0};
    } else if (size==4 && !memcmp(text,"menu",4)) {
        out={LocalAction::Menu,0,0};
    } else if (size==4 && !memcmp(text,"exit",4)) {
        out={LocalAction::Exit,0,0};
    } else return false;
    return true;
}

bool localApPasswordValid(const char *text)
{
    size_t size=0;
    for (; text[size]; ++size) {
        if (size==40 || text[size]<'!' || text[size]>'~') return false;
    }
    return size>=12;
}

bool localPairingPin(const char *text,uint32_t &out)
{
    if (strlen(text)!=6 || text[0]=='0' || !strcmp(text,"123456") || !strcmp(text,"654321")) return false;
    uint32_t pin=0;
    for (unsigned i=0;i<6;++i) {
        if (text[i]<'0' || text[i]>'9') return false;
        pin=pin*10+text[i]-'0';
    }
    if (pin%111111==0) return false;
    out=pin;
    return true;
}
