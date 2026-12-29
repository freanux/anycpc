#include "CPC.hpp"

#include "Exception.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstring>

namespace {

constexpr size_t SnapshotHeaderSize = 0x100;
constexpr size_t SnapshotVersion = 0x10;
constexpr size_t CpuAF = 0x11;
constexpr size_t CpuBC = 0x13;
constexpr size_t CpuDE = 0x15;
constexpr size_t CpuHL = 0x17;
constexpr size_t CpuRefresh = 0x19;
constexpr size_t CpuInterruptVector = 0x1a;
constexpr size_t CpuIFF1 = 0x1b;
constexpr size_t CpuIFF2 = 0x1c;
constexpr size_t CpuIX = 0x1d;
constexpr size_t CpuIY = 0x1f;
constexpr size_t CpuSP = 0x21;
constexpr size_t CpuPC = 0x23;
constexpr size_t CpuInterruptMode = 0x25;
constexpr size_t CpuAlternateAF = 0x26;
constexpr size_t CpuAlternateBC = 0x28;
constexpr size_t CpuAlternateDE = 0x2a;
constexpr size_t CpuAlternateHL = 0x2c;
constexpr size_t GateArrayPen = 0x2e;
constexpr size_t GateArrayPalette = 0x2f;
constexpr size_t GateArrayBorder = 0x3f;
constexpr size_t GateArrayRomConfig = 0x40;
constexpr size_t GateArrayRamConfig = 0x41;
constexpr size_t CrtcSelectedRegister = 0x42;
constexpr size_t CrtcRegisters = 0x43;
constexpr size_t UpperRomSelection = 0x55;
constexpr size_t PpiPortA = 0x56;
constexpr size_t PpiPortB = 0x57;
constexpr size_t PpiPortC = 0x58;
constexpr size_t PpiControl = 0x59;
constexpr size_t PsgSelectedRegister = 0x5a;
constexpr size_t PsgRegisters = 0x5b;
constexpr size_t SnapshotMemorySize = 0x6b;

constexpr std::array<byte, 8> SnapshotSignature{
    'M', 'V', ' ', '-', ' ', 'S', 'N', 'A'
};

word snapshot_word(const std::vector<byte>& data, size_t offset)
{
    return static_cast<word>(data[offset] |
                             (static_cast<word>(data[offset + 1]) << 8));
}

void set_snapshot_word(std::vector<byte>& data, size_t offset, word value)
{
    data[offset] = static_cast<byte>(value & 0xff);
    data[offset + 1] = static_cast<byte>(value >> 8);
}

}

std::vector<byte> CPC::save_snapshot(int memory_kb)
{
    if (memory_kb != 64 && memory_kb != 128) {
        throw Exception("Snapshot size must be 64 or 128 KB.");
    }

    const size_t bank_count = static_cast<size_t>(memory_kb / 16);
    std::vector<byte> snapshot(SnapshotHeaderSize + bank_count * BankSize, 0);
    std::copy(SnapshotSignature.begin(), SnapshotSignature.end(), snapshot.begin());
    snapshot[SnapshotVersion] = 1;

    set_snapshot_word(snapshot, CpuAF, get_AF());
    set_snapshot_word(snapshot, CpuBC, get_BC());
    set_snapshot_word(snapshot, CpuDE, reg_DE);
    set_snapshot_word(snapshot, CpuHL, reg_HL);
    snapshot[CpuRefresh] = static_cast<byte>((refresh_latch & 0x80) | (refresh_counter & 0x7f));
    snapshot[CpuInterruptVector] = int_I;
    snapshot[CpuIFF1] = int_IFF1 ? 1 : 0;
    snapshot[CpuIFF2] = int_IFF2 ? 1 : 0;
    set_snapshot_word(snapshot, CpuIX, reg_IX);
    set_snapshot_word(snapshot, CpuIY, reg_IY);
    set_snapshot_word(snapshot, CpuSP, reg_SP);
    set_snapshot_word(snapshot, CpuPC, reg_PC);
    snapshot[CpuInterruptMode] = int_IM;
    set_snapshot_word(snapshot, CpuAlternateAF, reg_AF_);
    set_snapshot_word(snapshot, CpuAlternateBC, reg_BC_);
    set_snapshot_word(snapshot, CpuAlternateDE, reg_DE_);
    set_snapshot_word(snapshot, CpuAlternateHL, reg_HL_);

    snapshot[GateArrayPen] = GateArray::border_col_selection
        ? 16 : static_cast<byte>(GateArray::pen_number & 0x0f);
    for (size_t pen = 0; pen < 16; ++pen) {
        snapshot[GateArrayPalette + pen] = GateArray::working_palette[pen];
    }
    snapshot[GateArrayBorder] = GateArray::border_palette;
    snapshot[GateArrayRomConfig] = GateArray::rom_config;
    snapshot[GateArrayRamConfig] = GateArray::ram_banking;

    snapshot[CrtcSelectedRegister] = CRTC::selected_register;
    std::copy_n(CRTC::registers, 18, snapshot.begin() + CrtcRegisters);
    snapshot[UpperRomSelection] = GateArray::expansions_rom;
    snapshot[PpiPortA] = static_cast<byte>(PPI8255::port_a);
    snapshot[PpiPortB] = static_cast<byte>(PPI8255::port_b);
    snapshot[PpiPortC] = static_cast<byte>(PPI8255::port_c);
    snapshot[PpiControl] = static_cast<byte>(PPI8255::control_byte);
    snapshot[PsgSelectedRegister] = PSG8912::selected_register;
    std::copy(PSG8912::ay_registers.begin(), PSG8912::ay_registers.end(), snapshot.begin() + PsgRegisters);
    set_snapshot_word(snapshot, SnapshotMemorySize, static_cast<word>(memory_kb));

    size_t output = SnapshotHeaderSize;
    for (size_t bank = 0; bank < bank_count; ++bank) {
        for (size_t address = 0; address < BankSize; ++address) {
            snapshot[output++] = Memory::banks[bank][address].data;
        }
    }
    return snapshot;
}

void CPC::load_snapshot(const std::vector<byte>& snapshot)
{
    if (snapshot.size() < SnapshotHeaderSize ||
        !std::equal(SnapshotSignature.begin(), SnapshotSignature.end(),
                    snapshot.begin())) {
        throw Exception("Not a valid CPC snapshot file.");
    }

    const byte version = snapshot[SnapshotVersion];
    if (version < 1 || version > 3) {
        throw Exception("Unsupported CPC snapshot version.");
    }

    int memory_kb = snapshot_word(snapshot, SnapshotMemorySize);
    if (memory_kb == 0) {
        memory_kb = 64; // WinCPC's original version-1 64 KB encoding.
    }
    if (memory_kb != 64 && memory_kb != 128) {
        throw Exception("Only 64 and 128 KB CPC snapshots are supported.");
    }

    const size_t bank_count = static_cast<size_t>(memory_kb / 16);
    const size_t required_size = SnapshotHeaderSize + bank_count * BankSize;
    if (snapshot.size() < required_size) {
        throw Exception("The CPC snapshot file is truncated.");
    }

    if (memory_kb == 128 && memory_type == MemoryType::Mem64k) {
        set_memory_type(MemoryType::Mem128k);
    }

    stop_autotype();
    breakpoint_bypass.reset();
    Z80::reset();
    GateArray::reset();
    VDU::reset();
    CRTC::reset();
    PPI8255::reset();
    PSG8912::reset();

    restore_snapshot_cpu(snapshot);
    restore_snapshot_gate_array(snapshot, memory_kb);
    restore_snapshot_crtc(snapshot);
    GateArray::expansions_rom = snapshot[UpperRomSelection];
    restore_snapshot_ppi(snapshot);
    restore_snapshot_psg(snapshot);

    size_t input = SnapshotHeaderSize;
    for (size_t bank = 0; bank < bank_count; ++bank) {
        for (size_t address = 0; address < BankSize; ++address) {
            Memory::banks[bank][address].data = snapshot[input++];
        }
    }

    GateArray::arrange_access_blocks();
    Keyboard::reset_matrix();
    PSG8912::rewind_buffer();
}

void CPC::restore_snapshot_cpu(const std::vector<byte>& snapshot)
{
    set_AF(snapshot_word(snapshot, CpuAF));
    set_BC(snapshot_word(snapshot, CpuBC));
    reg_DE = snapshot_word(snapshot, CpuDE);
    reg_HL = snapshot_word(snapshot, CpuHL);
    refresh_latch = snapshot[CpuRefresh] & 0x80;
    refresh_counter = snapshot[CpuRefresh] & 0x7f;
    int_I = snapshot[CpuInterruptVector];
    int_IFF1 = snapshot[CpuIFF1] != 0;
    int_IFF2 = snapshot[CpuIFF2] != 0;
    reg_IX = snapshot_word(snapshot, CpuIX);
    reg_IY = snapshot_word(snapshot, CpuIY);
    reg_SP = snapshot_word(snapshot, CpuSP);
    reg_PC = snapshot_word(snapshot, CpuPC);
    int_IM = snapshot[CpuInterruptMode] & 0x03;
    reg_AF_ = snapshot_word(snapshot, CpuAlternateAF);
    reg_BC_ = snapshot_word(snapshot, CpuAlternateBC);
    reg_DE_ = snapshot_word(snapshot, CpuAlternateDE);
    reg_HL_ = snapshot_word(snapshot, CpuAlternateHL);
}

void CPC::restore_snapshot_gate_array(const std::vector<byte>& snapshot, int memory_kb)
{
    const byte selected_pen = snapshot[GateArrayPen];
    GateArray::border_col_selection = selected_pen == 16;
    GateArray::pen_number = selected_pen & 0x0f;
    for (size_t pen = 0; pen < 16; ++pen) {
        const byte colour = snapshot[GateArrayPalette + pen] & 0x1f;
        GateArray::working_palette[pen] = colour;
        GateArray::working_colours[pen] = GateArray::original_colours[colour];
    }
    GateArray::border_palette = snapshot[GateArrayBorder] & 0x1f;
    GateArray::border_colour =
        GateArray::original_colours[GateArray::border_palette];
    GateArray::rom_config = snapshot[GateArrayRomConfig];
    GateArray::requested_scr_mode = GateArray::rom_config & 0x03;
    GateArray::scr_mode = GateArray::requested_scr_mode;
    GateArray::os_disabled = GateArray::rom_config & 0x04;
    GateArray::upper_disabled = GateArray::rom_config & 0x08;
    GateArray::selected_bank = 0;
    GateArray::ram_banking = memory_kb == 64
        ? 0 : (snapshot[GateArrayRamConfig] & 0x07) & ram_banking_mask;
}

void CPC::restore_snapshot_crtc(const std::vector<byte>& snapshot)
{
    const bool fixed_vsync_width = CRTC::crtc_type != CRTC::TypeUM6845;
    CRTC::select_register(snapshot[CrtcSelectedRegister]);
    for (size_t reg = 0; reg < 18; ++reg) {
        byte value = snapshot[CrtcRegisters + reg];
        if (fixed_vsync_width || (reg != 0 && reg != 1 && reg != 2 && reg != 3 && reg != 8)) {
            value &= CRTC::register_write_masks[reg][CRTC::crtc_type];
        }
        CRTC::registers[reg] = value;
    }
    CRTC::hsync_width = CRTC::registers[3] & 0x0f;
    CRTC::vsync_width = CRTC::registers[3] >> 4;
    CRTC::programmed_start_address = static_cast<word>(
        CRTC::registers[13] + (CRTC::registers[12] << 8));
    CRTC::scan_start_address = CRTC::programmed_start_address;
    CRTC::next_scan_address_latch = CRTC::programmed_start_address;
    if (CRTC::crtc_type == CRTC::TypeUM684R) {
        CRTC::write_type1_interlace(CRTC::registers[8]);
    } else if (CRTC::crtc_type == CRTC::TypeMC6845) {
        CRTC::interlaced_video_addressing = CRTC::registers[8] == 3;
    }
    CRTC::latch_horizontal_display_registers();
}

void CPC::restore_snapshot_ppi(const std::vector<byte>& snapshot)
{
    PPI8255::port_a = snapshot[PpiPortA];
    PPI8255::port_b = snapshot[PpiPortB];
    PPI8255::port_c = snapshot[PpiPortC];
    PPI8255::control_byte = snapshot[PpiControl];
}

void CPC::restore_snapshot_psg(const std::vector<byte>& snapshot)
{
    PSG8912::selected_register = snapshot[PsgSelectedRegister] & 0x0f;
    for (byte reg = 0; reg < 16; ++reg) {
        PSG8912::ay_write_reg(reg, snapshot[PsgRegisters + reg]);
    }
}
