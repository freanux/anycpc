#ifndef DEBUGGERSNAPSHOT_HPP
#define DEBUGGERSNAPSHOT_HPP

#include "Types.hpp"
#include "DebuggerDiscView.hpp"
#include "DebuggerMemoryView.hpp"

#include <array>
#include <string>
#include <vector>

struct DebuggerDisassemblyLine {
    word address = 0;
    bool current_pc = false;
    bool breakpoint = false;
    bool walkpoint = false;
    std::string hexcode;
    std::string opcode;
    std::string parameter;
    std::string remark;
};

struct DebuggerStackLine {
    word address = 0;
    word value = 0;
    bool current_sp = false;
};

struct DebuggerHexdumpLine {
    word address = 0;
    std::array<byte, 16> bytes{};
};

struct DebuggerDiscDumpLine {
    unsigned int address = 0;
    byte sector_id = 0;
    int byte_count = 0;
    bool alternate_sector = false;
    std::array<byte, 16> bytes{};
};

struct DebuggerDiscSnapshot {
    DebuggerDiscViewState view;
    std::array<bool, 2> inserted{};
    std::array<bool, 2> write_protected{};
    int side_count = 0;
    int track_count = 0;
    int track_size = 0;
    std::vector<DebuggerDiscDumpLine> lines;
};

struct DebuggerSnapshot {
    bool valid = false;

    word af = 0;
    word hl = 0;
    word de = 0;
    word bc = 0;
    word ix = 0;
    word iy = 0;
    word af_alt = 0;
    word hl_alt = 0;
    word de_alt = 0;
    word bc_alt = 0;
    word sp = 0;
    word pc = 0;

    byte i = 0;
    byte r = 0;
    byte im = 0;
    byte flags = 0;
    bool iff1 = false;
    bool iff2 = false;

    std::array<byte, 18> crtc_registers{};
    byte crtc_selected_register = 0;
    std::array<byte, 16> psg_registers{};
    byte psg_selected_register = 0;

    byte ppi_port_a = 0;
    byte ppi_port_b = 0;
    byte ppi_port_c = 0;
    byte ppi_control = 0;

    byte vdu_char_count = 0;
    int vdu_scanline = 0;
    word vdu_memory_address = 0;
    byte vdu_hsync_count = 0;
    byte vdu_vsync_count = 0;
    bool vdu_hsync_active = false;
    bool vdu_vsync_active = false;

    std::array<byte, 17> gate_array_palette{};
    std::array<rgb_t, 17> gate_array_colours{};
    byte gate_array_selected_pen = 0;
    byte gate_array_screen_mode = 0;

    bool lower_rom_disabled = false;
    bool upper_rom_disabled = false;
    std::array<byte, 4> memory_write_pages{};

    bool tape_inserted = false;
    bool tape_motor_on = false;
    bool tape_strobe_high = false;
    int tape_current_block = 0;
    int tape_block_length = 0;
    std::string tape_block_description;
    std::vector<std::string> tape_blocks;

    bool fdc_motor_on = false;
    std::string fdc_command;
    std::string fdc_direction;
    std::string fdc_phase;
    std::array<byte, 2> fdc_side{};
    std::array<byte, 2> fdc_track{};
    std::array<byte, 2> fdc_sector{};

    DebuggerDiscSnapshot disc;

    int beam_x = 0;
    int beam_y = 0;
    DebuggerMemoryViewState memory_view;

    std::vector<DebuggerDisassemblyLine> disassembly;
    std::vector<DebuggerStackLine> stack;
    std::vector<DebuggerHexdumpLine> hexdump;
};

#endif // DEBUGGERSNAPSHOT_HPP
