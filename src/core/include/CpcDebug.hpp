#ifndef CPCDEBUG_HPP
#define CPCDEBUG_HPP

#include "Types.hpp"

#include <array>
#include <cstdint>
#include <optional>

namespace CpcDebug {

enum class Error {
    None,
    NotPaused,
    InvalidRegister,
    InvalidValue,
    InvalidRange,
    InvalidBank,
    ReadOnly,
    Capacity
};

enum class Register {
    AF, F, BC, DE, HL, IX, IY, SP, PC,
    AFAlt, BCAlt, DEAlt, HLAlt,
    I, R, IM
};

struct CpuState {
    uint64_t t_state = 0;
    word af = 0;
    word bc = 0;
    word de = 0;
    word hl = 0;
    word ix = 0;
    word iy = 0;
    word sp = 0;
    word pc = 0;
    word af_alt = 0;
    word bc_alt = 0;
    word de_alt = 0;
    word hl_alt = 0;
    byte i = 0;
    byte r = 0;
    byte im = 0;
    bool iff1 = false;
    bool iff2 = false;
    bool halted = false;
};

struct LogicalAddress {
    uint32_t value;
};

enum class BankKind { Ram, OsRom, ExpansionRom };

struct Bank {
    BankKind kind;
    unsigned index; // RAM bank, expansion slot, or zero for OS ROM.
};

struct PhysicalAddress {
    Bank bank;
    uint32_t offset;
};

enum class LogicalWrite { VisibleRam, UnderRom };

struct Mapping {
    std::array<Bank, 4> read;
    std::array<Bank, 4> write;
    unsigned expansion_rom_slot;
};

enum class Session : uint64_t {};
enum class LogicalBreakpointOrder { Append, FirstLogical };
enum class StepBreakpointPolicy { Check, Ignore };

enum class WatchpointType { Write, Read, Access };
enum class DataAccess { Write, Read };

struct WatchpointHit {
    WatchpointType type;
    DataAccess access;
    word address;
    PhysicalAddress physical;
};

enum class StopReason {
    Pause, StepInto, StepOver, StepOut, PhysicalBreakpoint, LogicalBreakpoint, Reset, Watchpoint
};

struct StopEvent {
    uint64_t sequence;
    StopReason reason;
    word pc;
    uint64_t t_state;
    PhysicalAddress fetch;
    std::optional<Session> session;
    std::optional<WatchpointHit> watchpoint;
};

} // namespace CpcDebug

#endif
