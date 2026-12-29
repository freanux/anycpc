#include "Memory.hpp"

#include <algorithm>
#include <fstream>

const int Memory::OsRom = 36;
const int Memory::ExpansionRomBegin = 37;

Memory::Memory() : banks(std::make_unique<Bank[]>(AllRoms)) { }

Memory::~Memory() = default;

void Memory::reset() {
    data_hit.reset();
    clear_bank_data(0, OsRom);
    clear_walkpoints();
}

void Memory::clear_breakpoints() {
    for (int bank = 0; bank < AllRoms; ++bank) {
        for (auto& cell : banks[bank]) {
            cell.debug_flags &= WalkpointFlag;
        }
    }
    debug_points &= WatchFlags;
    ++physical_breakpoint_revision;
}

void Memory::set_breakpoint(word bank, word offset, bool enabled) {
    if (has_breakpoint(bank, offset) == enabled) {
        return;
    }
    banks[bank][offset].debug_flags ^= BreakpointFlag;
    if (enabled) {
        ++debug_points;
    } else {
        --debug_points;
    }
    ++physical_breakpoint_revision;
}

void Memory::clear_walkpoints() {
    for (int bank = 0; bank < AllRoms; ++bank) {
        for (auto& cell : banks[bank]) {
            cell.debug_flags &= static_cast<byte>(~WalkpointFlag);
        }
    }
}

std::vector<byte> Memory::debug_metadata() const {
    std::vector<byte> metadata;
    metadata.reserve(DebugMetadataSize);
    for (int bank = 0; bank < AllRoms; ++bank) {
        for (const auto& cell : banks[bank]) {
            metadata.push_back(cell.debug_flags);
        }
    }
    return metadata;
}

void Memory::set_debug_metadata(const std::vector<byte>& metadata) {
    if (metadata.size() != DebugMetadataSize) {
        throw MemoryException("Invalid breakpoint data size.");
    }

    std::size_t offset = 0;
    debug_points &= WatchFlags;
    for (int bank = 0; bank < AllRoms; ++bank) {
        for (auto& cell : banks[bank]) {
            cell.debug_flags = metadata[offset++];
            debug_points += (cell.debug_flags & BreakpointFlag) != 0;
        }
    }
    ++physical_breakpoint_revision;
}

void Memory::load_rom(int bank, const DataReader& data, bool mirror_to_all_banks) {
    load_rom(bank, read_rom(data), mirror_to_all_banks);
}

Memory::RomImage Memory::read_rom(const DataReader& data) {
    RomImage image{};
    char header[128];

    // read checksum
    data.reset();
    if (data.read(header, 128) != 128) {
        throw MemoryException("Not a valid ROM file.");
    }
    word checksum = 0;
    for (int i = 0; i < 0x43; i++) {
        checksum += static_cast<byte>(header[i]);
    }
    const word stored_checksum =
        (static_cast<word>(static_cast<byte>(header[0x43])) << 8) |
        static_cast<byte>(header[0x44]);
    if (checksum == stored_checksum) {
        if (data.read(image.data(), 128) != 128) {
            throw MemoryException("Not a valid ROM file.");
        }
    } else {
        std::copy(header, header + 128, image.begin());
    }

    // read rom
    if (data.read(image.data() + 128, image.size() - 128) != image.size() - 128) {
        throw MemoryException("Not a valid ROM file.");
    }
    return image;
}

void Memory::load_rom(int bank, const RomImage& image, bool mirror_to_all_banks) {
    for (std::size_t address = 0; address < BankSize; ++address) {
        banks[bank][address].data = image[address];
        if (mirror_to_all_banks) {
            for (int j = 1; j < 16; j++) {
                banks[bank + j][address].data = image[address];
            }
        }
    }
}

void Memory::clear_rom(int bank, bool mirror_to_all_banks) {
    clear_bank_data(bank, bank + (mirror_to_all_banks ? 16 : 1));
}

template<bool Watched>
void Memory::store_byte(word address, byte content) {
    const word bank = page_write[address >> 14];
    banks[bank][address & BankAddressMask].data = content;
#ifdef ANYCPC_Z80_TRACE
    z80_trace::memory_access(true, bank, address, content);
#endif
    if constexpr (Watched) {
        record_data_access(CpcDebug::DataAccess::Write, address, bank);
    }
}

void Memory::write_byte(word address, byte content) {
    store_byte<false>(address, content);
}

void Memory::write_cpu_byte(word address, byte content) {
    if (debug_points & WriteWatch) {
        write_watched_byte(address, content);
    } else {
        write_byte(address, content);
    }
}

byte Memory::read_watched_byte(word address) {
    return load_byte<true>(address);
}

void Memory::write_watched_byte(word address, byte content) {
    store_byte<true>(address, content);
}

word Memory::read_word(word address) {
    return (read_byte(address) | (read_byte(address + 1) * 256));
}

word Memory::read_cpu_word(word address) {
    if (!(debug_points & ReadWatch)) return read_word(address);
    const byte low = read_watched_byte(address);
    const byte high = read_watched_byte(address + 1);
    return low | (high * 256);
}

void Memory::write_word(word address, word content) {
    write_byte(address, content & 0xff);
    write_byte(address + 1, content >> 8);
}

void Memory::write_cpu_word(word address, word content) {
    if (debug_points & WriteWatch) {
        write_watched_byte(address, content & 0xff);
        write_watched_byte(address + 1, content >> 8);
    } else {
        write_word(address, content);
    }
}

void Memory::update_watchpoint_access() {
    using CpcDebug::WatchpointType;
    debug_points &= ~WatchFlags;
    for (const auto& range : watchpoints) {
        if (range.type != WatchpointType::Read) debug_points |= WriteWatch;
        if (range.type != WatchpointType::Write) debug_points |= ReadWatch;
    }
}

void Memory::record_data_access(CpcDebug::DataAccess access, word address, word bank) {
    using CpcDebug::DataAccess;
    using CpcDebug::WatchpointType;
    if (data_hit) return;
    const auto type = access == DataAccess::Read ? WatchpointType::Read : WatchpointType::Write;
    for (const auto& range : watchpoints) {
        if (address >= range.begin && address < range.end &&
            (range.type == type || range.type == WatchpointType::Access)) {
            data_hit = DataHit{range.session, range.type, access, address, bank};
            return;
        }
    }
}

void Memory::clear_bank_data(int first_bank, int end_bank) {
    for (int bank = first_bank; bank < end_bank; ++bank) {
        for (auto& cell : banks[bank]) {
            cell.data = 0;
        }
    }
}
