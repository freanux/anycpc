#ifndef _MEMORY_HPP_
#define _MEMORY_HPP_

#include "Types.hpp"
#include "Exception.hpp"
#include "DataReader.hpp"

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

    byte read_byte(word address) {
        const word bank = page_read[address >> 14];
        const byte value = banks[bank][address & BankAddressMask].data;
#ifdef ANYCPC_Z80_TRACE
        z80_trace::memory_access(false, bank, address, value);
#endif
        return value;
    }

    void write_byte(word address, byte content);
    word read_word(word address);
    void write_word(word address, word content);
    void clear_bank_data(int first_bank, int end_bank);
    bool has_breakpoint(word bank, word offset) const {
        return (banks[bank][offset].debug_flags & BreakpointFlag) != 0;
    }
    void set_breakpoint(word bank, word offset, bool enabled);

    std::size_t physical_breakpoints = 0;
    uint64_t physical_breakpoint_revision = 0;
};

#endif
