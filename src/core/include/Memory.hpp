#ifndef _MEMORY_HPP_
#define _MEMORY_HPP_

#include "Types.hpp"
#include "Exception.hpp"
#include "DataReader.hpp"
#include "CpcDebug.hpp"

#include <array>
#include <memory>
#include <vector>

class MemoryException : public Exception {
public:
    MemoryException(const char *msg) : Exception(msg) { }
    MemoryException(const std::string& msg) : Exception(msg) { }
};

class Memory {
    friend class CPC;
    friend class Z80;
    friend class Debugger;
    friend class CRTC;
    friend class GateArray;

private:
    Memory(const Memory&);
    Memory& operator=(const Memory&);

public:
    static constexpr std::size_t BankSize = 0x4000;
    static const int AllRoms = 54;
    static const int OsRom;
    static const int ExpansionRomBegin;
    static constexpr std::size_t DebugMetadataSize = AllRoms * BankSize;

    using RomImage = std::array<byte, BankSize>;

    Memory();
    ~Memory();

    void clear_breakpoints();
    void clear_walkpoints();
    std::vector<byte> debug_metadata() const;
    void set_debug_metadata(const std::vector<byte>& metadata);
    void load_rom(int bank, const DataReader& data, bool mirror_to_all_banks);
    void load_rom(int bank, const RomImage& image, bool mirror_to_all_banks);
    static RomImage read_rom(const DataReader& data);
    void clear_rom(int bank, bool mirror_to_all_banks = false);

private:
    struct Cell {
        byte data;
        byte debug_flags;
    };

    static_assert(sizeof(Cell) == 2, "Each address stores one data byte and one debug byte.");
    using Bank = std::array<Cell, BankSize>;
    static constexpr word BankAddressMask = BankSize - 1;
    static constexpr byte BreakpointFlag = 0x01;
    static constexpr byte WalkpointFlag = 0x80;

    std::unique_ptr<Bank[]> banks;
    word page_read[4];
    word page_write[4];

    void reset();

    template<bool Watched>
    byte load_byte(word address) {
        const word bank = page_read[address >> 14];
        const byte value = banks[bank][address & BankAddressMask].data;
#ifdef ANYCPC_Z80_TRACE
        z80_trace::memory_access(false, bank, address, value);
#endif
        if constexpr (Watched) {
            record_data_access(CpcDebug::DataAccess::Read, address, bank);
        }
        return value;
    }

    byte read_byte(word address) { return load_byte<false>(address); }
    void write_byte(word address, byte content);
    word read_word(word address);
    void write_word(word address, word content);
    byte read_cpu_byte(word address) {
        if (debug_points & ReadWatch) return read_watched_byte(address);
        return read_byte(address);
    }
    word read_cpu_word(word address);
    void write_cpu_byte(word address, byte content);
    void write_cpu_word(word address, word content);
    // Keep the watched accesses out of the instruction handlers' register allocation.
    [[gnu::cold, gnu::noinline]] byte read_watched_byte(word address);
    [[gnu::cold, gnu::noinline]] void write_watched_byte(word address, byte content);
    template<bool Watched> void store_byte(word address, byte content);
    void clear_bank_data(int first_bank, int end_bank);
    bool has_breakpoint(word bank, word offset) const {
        return (banks[bank][offset].debug_flags & BreakpointFlag) != 0;
    }
    void set_breakpoint(word bank, word offset, bool enabled);

    // Keep the breakpoint count and watchpoint flags in the same boundary check.
    static constexpr std::size_t WriteWatch = std::size_t{1} << 30;
    static constexpr std::size_t ReadWatch = std::size_t{1} << 31;
    static constexpr std::size_t WatchFlags = WriteWatch | ReadWatch;
    static_assert(DebugMetadataSize < WriteWatch);
    std::size_t debug_points = 0;
    uint64_t physical_breakpoint_revision = 0;

    struct WatchpointRange {
        CpcDebug::Session session;
        CpcDebug::WatchpointType type;
        uint32_t begin;
        uint32_t end;
    };
    struct DataHit {
        CpcDebug::Session session;
        CpcDebug::WatchpointType type;
        CpcDebug::DataAccess access;
        word address;
        word bank;
    };
    std::vector<WatchpointRange> watchpoints;
    std::optional<DataHit> data_hit;
    void update_watchpoint_access();
    void record_data_access(CpcDebug::DataAccess access, word address, word bank);
};

#endif
