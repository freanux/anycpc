#ifndef _TYPES_HPP_
#define _TYPES_HPP_

#include <cstdint>

using byte = std::uint8_t;
using word = std::uint16_t;
using dword = std::uint32_t;

static_assert(sizeof(byte) == 1, "byte must be exactly 8 bits");
static_assert(sizeof(word) == 2, "word must be exactly 16 bits");
static_assert(sizeof(dword) == 4, "dword must be exactly 32 bits");

typedef struct rgb {
    rgb() : r(0), g(0), b(0) { }
    rgb(byte r, byte g, byte b) : r(r), g(g), b(b) { }

    byte r;
    byte g;
    byte b;
} rgb_t;

#endif
