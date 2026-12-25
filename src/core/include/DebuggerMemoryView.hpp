#ifndef DEBUGGERMEMORYVIEW_HPP
#define DEBUGGERMEMORYVIEW_HPP

#include "Types.hpp"

#include <array>

enum class DebuggerMemoryView {
    Read,
    Write,
    Manual
};

struct DebuggerMemoryViewState {
    DebuggerMemoryView view = DebuggerMemoryView::Read;
    std::array<byte, 4> pages{{0, 1, 2, 3}};
    bool lower_rom_enabled = false;
    bool upper_rom_enabled = false;
    byte expansion_rom = 0;
};

#endif // DEBUGGERMEMORYVIEW_HPP
