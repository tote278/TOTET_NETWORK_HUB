#pragma once
#include <stddef.h>
#include <stdint.h>

enum class LocalAction : uint8_t { View, Game, Key, Menu, Exit };
struct LocalCommand { LocalAction kind; uint8_t value; uint8_t level; };
constexpr size_t LocalCommandCap=8;

bool localCommandParse(const char *text,size_t size,LocalCommand &out);
bool localApPasswordValid(const char *text);
bool localPairingPin(const char *text,uint32_t &out);
