#include "CPC.hpp"
#include "CpcClock.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <utility>

static const int AutoTypeDelayType = 1;
static const int AutoTypeDelayRelease = 2;

namespace {

inline std::int64_t get_microseconds() {
    const auto elapsed = std::chrono::steady_clock::now().time_since_epoch();
    return std::chrono::duration_cast<std::chrono::microseconds>(elapsed).count();
}

DebuggerDiscSnapshot create_disc_snapshot(const DebuggerDiscViewState& disc_view,
                                           const std::array<const DSK*, 2>& disks) {
    DebuggerDiscSnapshot disc;
    disc.view = disc_view;
    disc.view.drive = std::clamp(disc.view.drive, 0, 1);
    disc.view.line_count = std::clamp(disc.view.line_count, 1, 256);
    for (int drive = 0; drive < 2; ++drive) {
        const DSK *disk = disks[drive];
        disc.inserted[drive] = disk != nullptr;
        disc.write_protected[drive] = disk && disk->is_write_protected();
    }

    const DSK *selected_disk = disks[disc.view.drive];
    if (selected_disk) {
        disc.side_count = selected_disk->get_side_count();
        disc.track_count = selected_disk->get_track_count();
        disc.view.side = std::clamp(
            disc.view.side, 0, std::max(0, disc.side_count - 1));
        disc.view.track = std::clamp(
            disc.view.track, 0, std::max(0, disc.track_count - 1));

        const size_t track_size = selected_disk->get_track_size(
            disc.view.track, disc.view.side);
        disc.track_size = static_cast<int>(track_size);
        const int total_lines = static_cast<int>((track_size + 15) / 16);
        // The frontend decides how many complete rows fit in its viewport.  Keep
        // first_line independent of the requested (partially visible) row count
        // so the final physical line can be aligned fully at the bottom.
        const int maximum_first_line = std::max(0, total_lines - 1);
        disc.view.first_line = std::clamp(
            disc.view.first_line, 0, maximum_first_line);

        const byte *track_data = selected_disk->get_track_data(
            disc.view.track, disc.view.side);
        const int visible_lines = std::min(
            disc.view.line_count,
            std::max(0, total_lines - disc.view.first_line));
        disc.lines.reserve(visible_lines);
        for (int line_index = 0; line_index < visible_lines; ++line_index) {
            DebuggerDiscDumpLine line;
            line.address = static_cast<unsigned int>(
                (disc.view.first_line + line_index) * 16);
            line.byte_count = std::min<int>(16, track_size - line.address);
            const auto sector = selected_disk->get_track_sector(disc.view.track, disc.view.side, line.address);
            line.sector_id = sector.id;
            line.alternate_sector = sector.index >= 0 && (sector.index & 1) != 0;
            std::copy_n(track_data + line.address, line.byte_count, line.bytes.begin());
            disc.lines.push_back(std::move(line));
        }
    } else {
        disc.view.side = 0;
        disc.view.track = 0;
        disc.view.first_line = 0;
    }
    return disc;
}

// A10 and A7 select the interface. A8 selects the 765 or the motor latch.
constexpr word fdc_port_mask = 0x0580;

bool is_fdc_register_port(word address) {
    return (address & fdc_port_mask) == 0x0100;
}

bool is_fdc_motor_port(word address) {
    return (address & fdc_port_mask) == 0;
}

bool is_fdc_write_port(word address) {
    return is_fdc_motor_port(address) || (is_fdc_register_port(address) && (address & 1));
}

} // namespace

CPC::CPC() :
    Interface(),
    SoundController(get_interface()),
    Memory(),
    Debugger(get_memory()),
    GateArray(get_memory()),
    PPI8255(),
    Z80(get_memory(), get_debugger(), get_gatearray()),
    VDU(),
    CRTC(get_vdu(), get_memory(), get_gatearray(), get_z80()),
    FDC(get_interface(), get_sound_controller()),
    PSG8912(get_interface(), get_printer(), get_tape()),
    Keyboard(Keyboard::TypeQWERTY),
    Tape(),
    Printer(),
    disp_fps_counter(0), disp_emulation_speed(0),
    emulation_running(false), execution_mode(ExecutionMode::Running),
    memory_type(MemoryType::Mem64k), tv_system(TVSystem::PAL), selected_bank_mask(0),
    ram_banking_mask(0), setting_50hz(16), cycle_count(CpcClock::PalFrameTStates),
    cycle_timer_cycles(0), fps_counter(0), autotype(false),
    autotype_pos(0), autotype_release(false), autotype_counter(0) { }

CPC::~CPC() { }

Interface& CPC::get_interface() { return *this; }

SoundController& CPC::get_sound_controller() { return *this; }

Memory& CPC::get_memory() { return *this; }

Debugger& CPC::get_debugger() { return *this; }

GateArray& CPC::get_gatearray() { return *this; }

PPI8255& CPC::get_ppi8255() { return *this; }

Z80& CPC::get_z80() { return *this; }

VDU& CPC::get_vdu() { return *this; }

CRTC& CPC::get_crtc() { return *this; }

FDC& CPC::get_fdc() { return *this; }

PSG8912& CPC::get_psg8912() { return *this; }

Keyboard& CPC::get_keyboard() { return *this; }

Tape& CPC::get_tape() { return *this; }

Printer& CPC::get_printer() { return *this; }

void CPC::run() {
    emulation_running = true;
    last_fps_update_us = get_microseconds();
    if (slice_audio_pending) {
        slice_audio_pending = false;
        wait_for_frame_audio();
    }
    execute();
}

CPC::SliceResult CPC::run_slice(std::size_t instruction_budget) {
    if (instruction_budget == 0) {
        return {0, 0, SliceStop::BudgetExhausted};
    }
    if (slice_audio_pending) {
        if (!submit_frame_audio()) {
            return {0, 0, SliceStop::AudioPending};
        }
        slice_audio_pending = false;
    }
    if (execution_mode == ExecutionMode::Paused) {
        return {0, 0, SliceStop::Paused};
    }
    if (!emulation_running) {
        emulation_running = true;
        last_fps_update_us = get_microseconds();
    }

    // At instruction boundaries the FDC has consumed any deferred I/O ticks.
    const uint64_t start_t_states = FDC::clock_t_states;
    for (std::size_t executed = 0; executed < instruction_budget;) {
        const bool audio_ready = execute_instruction();
        ++executed;
        const uint64_t elapsed_t_states = FDC::clock_t_states - start_t_states;
        if (!emulation_running) {
            return {executed, elapsed_t_states, SliceStop::Stopped};
        }
        if (!audio_ready) {
            slice_audio_pending = true;
            return {executed, elapsed_t_states, SliceStop::AudioPending};
        }
        if (execution_mode == ExecutionMode::Paused) {
            return {executed, elapsed_t_states, SliceStop::Paused};
        }
    }
    return {instruction_budget, FDC::clock_t_states - start_t_states, SliceStop::BudgetExhausted};
}

void CPC::quit() {
    emulation_running = false;
    slice_audio_pending = false;
}

void CPC::resume() {
    if (execution_mode == ExecutionMode::Running) {
        return;
    }

    execution_mode = ExecutionMode::Running;
    state_changed();
}

void CPC::pause() {
    if (execution_mode == ExecutionMode::Paused) {
        return;
    }

    Debugger::stepover = 0;
    Debugger::stepout = 0;
    execution_mode = ExecutionMode::Paused;
    render(RenderModeDebugger);
    state_changed();
}

void CPC::step_into() {
    if (execution_mode != ExecutionMode::Paused) {
        return;
    }

    Debugger::stepover = 0;
    Debugger::stepout = 0;
    execution_mode = ExecutionMode::StepInto;
    state_changed();
}

void CPC::step_over() {
    if (execution_mode != ExecutionMode::Paused) {
        return;
    }

    Debugger::disassembly_t instruction;
    Debugger::disassemble(reg_PC, &instruction);
    Debugger::stepover_address = instruction.next_address;
    Debugger::stepover = 1;
    Debugger::stepout = 0;
    Debugger::bp_break_at_pc = Debugger::stepover_address;
    Debugger::bp_stepover_sp = reg_SP;
    execution_mode = ExecutionMode::StepOver;
    state_changed();
}

void CPC::step_out() {
    if (execution_mode != ExecutionMode::Paused) {
        return;
    }

    Debugger::stepover = 0;
    Debugger::stepout = 1;
    Debugger::bp_break_at_pc = -1;
    Debugger::bp_stepover_sp = (reg_SP + 2) & 0xffff;
    execution_mode = ExecutionMode::StepOut;
    state_changed();
}

void CPC::reset() {
    const bool was_paused = execution_mode == ExecutionMode::Paused;

    Memory::reset();
    Z80::reset();
    GateArray::reset();
    VDU::reset();
    CRTC::reset();
    pending_fdc_write_port.reset();
    FDC::reset();
    PSG8912::reset();
    Keyboard::reset();
    Tape::reset();

    if (was_paused) {
        render(RenderModeDebugger);
        state_changed();
    } else if (Debugger::is_breakpoint(reg_PC)) {
        pause();
    }
}

void CPC::set_memory_type(MemoryType type) {
    memory_type = type;

    switch (type) {
        case MemoryType::Mem64k:
            selected_bank_mask = 0x00;
            ram_banking_mask = 0x00;
            break;

        case MemoryType::Mem128k:
            selected_bank_mask = 0x00;
            ram_banking_mask = 0xff;
            break;

        case MemoryType::Mem576k:
            selected_bank_mask = 0xff;
            ram_banking_mask = 0xff;
            break;
    }
}

CPC::MemoryType CPC::get_memory_type() const {
    return memory_type;
}

void CPC::set_tv_system(TVSystem system) {
    tv_system = system;

    switch (system) {
        case TVSystem::PAL:
            setting_50hz = 16;
            break;

        case TVSystem::NTSC:
            setting_50hz = 0;
            break;
    }
}

CPC::TVSystem CPC::get_tv_system() const {
    return tv_system;
}

void CPC::start_autotype(const char *text) {
    Keyboard::reset_matrix();
    autotype_text.assign(text);
    autotype_pos = 0;
    autotype_counter = AutoTypeDelayRelease;
    autotype_release = false;
    autotype = true;
}

void CPC::stop_autotype() {
    autotype = false;
    Keyboard::reset_matrix();
}

bool CPC::is_autotype_active() const {
    return autotype;
}

CPC::ExecutionMode CPC::get_execution_mode() const {
    return execution_mode;
}

uint64_t CPC::get_t_state() const {
    return FDC::clock_t_states;
}

CPC::BeamPosition CPC::get_beam_position() const {
    return {
        VDU::beam_x_in_frame(),
        VDU::framebuffer_y
    };
}

DebuggerSnapshot CPC::create_debugger_snapshot(word disassembly_address, int disassembly_line_count,
                                               word stack_address, int stack_line_count,
                                               word hexdump_address, int hexdump_line_count,
                                               const DebuggerDiscViewState& disc_view) {
    DebuggerSnapshot snapshot;
    snapshot.valid = true;
    snapshot.af = get_AF();
    snapshot.hl = reg_HL;
    snapshot.de = reg_DE;
    snapshot.bc = get_BC();
    snapshot.ix = reg_IX;
    snapshot.iy = reg_IY;
    snapshot.af_alt = reg_AF_;
    snapshot.hl_alt = reg_HL_;
    snapshot.de_alt = reg_DE_;
    snapshot.bc_alt = reg_BC_;
    snapshot.sp = reg_SP;
    snapshot.pc = reg_PC;
    snapshot.i = int_I;
    snapshot.r = (refresh_latch & 0x80) | (refresh_counter & 0x7f);
    snapshot.im = int_IM;
    snapshot.flags = get_F();
    snapshot.iff1 = int_IFF1 != 0;
    snapshot.iff2 = int_IFF2 != 0;
    std::copy(std::begin(registers), std::end(registers),
              snapshot.crtc_registers.begin());
    snapshot.crtc_selected_register = CRTC::selected_register;
    std::copy(ay_registers.begin(), ay_registers.end(),
              snapshot.psg_registers.begin());
    snapshot.psg_selected_register = PSG8912::selected_register;

    snapshot.ppi_port_a = static_cast<byte>(PPI8255::port_a);
    snapshot.ppi_port_b = static_cast<byte>(PPI8255::port_b);
    snapshot.ppi_port_c = static_cast<byte>(PPI8255::port_c);
    snapshot.ppi_control = static_cast<byte>(PPI8255::control_byte);

    const auto video_status = CRTC::video_status();
    snapshot.vdu_char_count = video_status.character;
    snapshot.vdu_scanline = VDU::lines_since_frame_start;
    snapshot.vdu_memory_address = video_status.video_address;
    snapshot.vdu_hsync_active = video_status.hsync_active;
    // The debugger displays Gate Array blanking in its VSync fields.
    snapshot.vdu_vsync_active = video_status.vertical_blanking_active;
    snapshot.vdu_hsync_count = video_status.hsync_count;
    snapshot.vdu_vsync_count = video_status.blanking_hsync_count;

    for (size_t index = 0; index < 16; ++index) {
        snapshot.gate_array_palette[index] = GateArray::working_palette[index];
        snapshot.gate_array_colours[index] = GateArray::working_colours[index];
    }
    snapshot.gate_array_palette[16] = GateArray::border_palette;
    snapshot.gate_array_colours[16] = GateArray::border_colour;
    snapshot.gate_array_selected_pen = GateArray::border_col_selection
        ? 16 : GateArray::pen_number;
    snapshot.gate_array_screen_mode = GateArray::scr_mode;

    snapshot.lower_rom_disabled = GateArray::os_disabled != 0;
    snapshot.upper_rom_disabled = GateArray::upper_disabled != 0;
    std::copy(std::begin(Memory::page_write), std::end(Memory::page_write),
              snapshot.memory_write_pages.begin());

    snapshot.tape_inserted = Tape::is_tape_inserted();
    snapshot.tape_motor_on = Tape::is_tape_motor_on();
    snapshot.tape_strobe_high = Tape::is_tape_ear_high();
    snapshot.tape_current_block = Tape::tape_current_block();
    snapshot.tape_block_length = Tape::tape_debugger_block_length();
    const int tape_blocks = Tape::tape_block_count();
    snapshot.tape_blocks.reserve(tape_blocks);
    for (int block = 0; block < tape_blocks; ++block) {
        snapshot.tape_blocks.push_back(Tape::tape_block_description(block, Tape::tape_block_id(block)));
    }
    snapshot.tape_block_description = snapshot.tape_current_block >= 0 && snapshot.tape_current_block < tape_blocks
        ? snapshot.tape_blocks[snapshot.tape_current_block] : "[no tape]";

    snapshot.fdc_motor_on = FDC::motor_on != 0;
    snapshot.fdc_command = FDC::fdc_command_name(FDC::active_command.kind);
    snapshot.fdc_direction = FDC::active_command.transfer_direction == FDC::DirectionFDCtoCPU
        ? "FDC to CPU" : "CPU to FDC";
    switch (FDC::phase) {
        case FDC::PhaseCommand: snapshot.fdc_phase = "Command"; break;
        case FDC::PhaseExecute: snapshot.fdc_phase = "Execution"; break;
        case FDC::PhaseResult: snapshot.fdc_phase = "Result"; break;
    }
    for (size_t drive = 0; drive < snapshot.fdc_side.size(); ++drive) {
        snapshot.fdc_side[drive] = FDC::drives[drive].selected_head;
        snapshot.fdc_track[drive] = FDC::drives[drive].current_track;
        snapshot.fdc_sector[drive] = FDC::drives[drive].sector_index;
    }

    snapshot.disc = create_disc_snapshot(disc_view, {FDC::get_disk(0), FDC::get_disk(1)});

    const BeamPosition beam = get_beam_position();
    snapshot.beam_x = beam.x;
    snapshot.beam_y = beam.y;
    Debugger::capture_memory_views(snapshot, disassembly_address, disassembly_line_count,
                                   stack_address, stack_line_count, hexdump_address, hexdump_line_count);
    return snapshot;
}

bool CPC::disassembly_contains_address(word first_address, word address, int line_count) {
    word current_address = first_address;
    for (int i = 0; i < line_count; ++i) {
        if (current_address == address) {
            return true;
        }
        current_address = next_disassembly_address(current_address);
    }
    return false;
}

bool CPC::stack_contains_address(word first_address, word address, int line_count) {
    word current_address = first_address;
    for (int i = 0; i < line_count; ++i) {
        if (current_address == address) {
            return true;
        }
        current_address += 2;
    }
    return false;
}

word CPC::previous_disassembly_address(word address) {
    static const int MaximumZ80InstructionLength = 4;

    for (int distance = MaximumZ80InstructionLength; distance > 0; --distance) {
        const int candidate_address = static_cast<int>(address) - distance;
        if (candidate_address < 0) {
            continue;
        }

        Debugger::disassembly_t instruction;
        Debugger::disassemble(static_cast<word>(candidate_address), &instruction);
        if (instruction.next_address == address) {
            return static_cast<word>(candidate_address);
        }
    }

    return static_cast<word>(address - 1);
}

word CPC::next_disassembly_address(word address) {
    Debugger::disassembly_t instruction;
    Debugger::disassemble(address, &instruction);
    return instruction.next_address;
}

void CPC::write_ay_bus(byte value) {
    const byte control = PSG8912::psg_control & 0xc0;
    if (control == 0xc0) {
        PSG8912::selected_register = value;
    } else if (control == 0x80 && PSG8912::selected_register < 16) {
        PSG8912::ay_write_reg(PSG8912::selected_register, value);
    }
}

void CPC::apply_port_c_outputs(bool direct_write) {
    if (PPI8255::port_c_lower_is_output()) {
        Keyboard::scanline = PPI8255::port_c;
        if (direct_write && autotype && Keyboard::scanline == 64) {
            --autotype_counter;
        }
    }
    if (PPI8255::port_c_upper_is_output()) {
        set_tape_motor((PPI8255::port_c & 0x10) != 0);
        Tape::tape_wr = PPI8255::port_c & 0x20;
        PSG8912::psg_control = PPI8255::port_c;
        write_ay_bus(PPI8255::port_a);
    }
}

void CPC::write_ppi_register(byte reg, byte value) {
    switch (reg) {
        case 0: // Port A.
            PPI8255::port_a = value;
            if (PPI8255::port_a_is_output()) {
                write_ay_bus(value);
            }
            break;

        case 1: // Port B.
            PPI8255::port_b = value;
            break;

        case 2: // Port C.
            PPI8255::port_c = value;
            apply_port_c_outputs(true);
            break;

        case 3: // Mode set or Port C bit set/reset.
            if (value & 0x80) {
                PPI8255::write_mode(value);
            } else {
                PPI8255::write_port_c_bit(value);
                apply_port_c_outputs(false);
            }
            break;
    }
}

void CPC::set_rom_disabled(bool lower_rom, bool disabled)
{
    const byte mask = lower_rom ? 0x04 : 0x08;
    if (disabled) {
        GateArray::rom_config |= mask;
    } else {
        GateArray::rom_config &= static_cast<byte>(~mask);
    }

    if (lower_rom) {
        GateArray::os_disabled = GateArray::rom_config & mask;
    } else {
        GateArray::upper_disabled = GateArray::rom_config & mask;
    }
    GateArray::arrange_access_blocks();
}

void CPC::set_tape_motor(bool on)
{
    if (on) {
        PPI8255::port_c |= 0x10;
    } else {
        PPI8255::port_c &= ~0x10;
    }
    Tape::motor_on = on ? 1 : 0;
}

void CPC::set_tape_block(int block)
{
    Tape::seek_tape_block(block);
}

void CPC::set_fdc_motor(bool on)
{
    FDC::motor_control(on ? 1 : 0);
}

byte CPC::in_handler(word address) {
    // ************************     crtc
    if (!(address & 0x4000)) {
        if ((address & 0x0300) == 0x0300) {
            return CRTC::read_selected_register();
        }
        if ((address & 0x0300) == 0x0200 && CRTC::crtc_type == CRTC::TypeUM684R) {
            return CRTC::type1_status_border ? 0x20 : 0x00;
        }
    }

    // ************************     ppi
    if (!(address & 0x0800)) {
        switch (address & 0x0300) {
            case 0x0000: // read from port a
                if (PPI8255::control_byte & 0x10) {
                    if ((PSG8912::psg_control & 0xC0) == 0x40 && PSG8912::selected_register < 16) {
                        const byte reg = PSG8912::selected_register;
                        if (reg == 14) {
                            if (autotype && PSG8912::ay_port_a_is_input()) {
                                process_autotype();
                            }
                            return PSG8912::ay_read_reg(reg, Keyboard::matrix[Keyboard::scanline & 0x0f]);
                        }
                        return PSG8912::ay_read_reg(reg);
                    }
                } else {
                    return PPI8255::port_a;
                }
                break;

            case 0x0100: // read from port b
                if (PPI8255::control_byte & 0x02) {
                    // bit 8     = 0x80       , tape level high
                    // bit 7     = 0x40       , printer ready
                    // bit 6     = 0x20       , ????
                    // bit 5     = 0x10       , 50 hz
                    // bit 4 - 2 = 0x02 - 0x0f, brand bridges
                    // bit 1     = 0x01       , in vsync
                    return (Tape::ear_bit | Printer::printer_online | setting_50hz | GateArray::cpc_brand | CRTC::crtc_vsync_active);
                } else {
                    return PPI8255::port_b;
                }
                break;

            case 0x0200: // read from port c
                byte direction = (PPI8255::control_byte & 0x09);
                byte result = PPI8255::port_c;
                if (direction) {
                    if (direction & 0x08) {
                        result = (PPI8255::port_c & 0x0F);
                        byte val = (PPI8255::port_c & 0xC0);
                        if (val == 0xC0) val = 0x80;
                        result |= (val | 020);
                        if (Tape::motor_on) result |= 0x10;
                    }
                    if (!(direction & 0x01)) result |= 0x0F;
                }
                return result;
                break;
        }
    }

    // ************************     periphery // fdc
    if (is_fdc_register_port(address)) {
        return (address & 1) ? FDC::read_fdc_data() : FDC::read_fdc_status();
    }

    // ************************     CPC++ Identification
    if (address == 0xFEFE) {
        return 0x9A;
    }

    // ************************     default return value
    return 0xFF;
}

byte CPC::block_in_handler(word address, int elapsed_t_states) {
    if (!is_fdc_register_port(address)) {
        update_states(elapsed_t_states);
        return in_handler(address);
    }

    // INI/IND sample I/O in the fourth microsecond. The fifth is the RAM write.
    constexpr int memory_write_t_states = 4;
    advance_components(elapsed_t_states, elapsed_t_states - memory_write_t_states);
    const byte value = in_handler(address);
    FDC::update_states(memory_write_t_states);
    return value;
}

byte CPC::block_out_handler(int elapsed_t_states) {
    const byte next_b = static_cast<byte>(reg_B - 1);
    const word address = (static_cast<word>(next_b) << 8) | reg_C;
    if (CRTC::crtc_type != CRTC::TypeUM684R || (address & 0x4300) != 0x0100 ||
        CRTC::selected_register != 0) {
        return Z80::block_out_handler(elapsed_t_states);
    }

    // On the UM6845R, a block OUT to R0 can reach the total comparator
    // before the preceding character hands over to C0=0 (ACCC §13.3).
    update_states(elapsed_t_states - 4);
    const byte value = Memory::read_byte(reg_HL);
    CRTC::write_timed_register(0, value, CRTC::EarlyVideoWriteDot);
    update_states(4);
    t_states = 4;
    reg_B = next_b;
    write_port(address, value, CRTC::EarlyVideoWriteDot, is_fdc_write_port(address), /*crtc_already_written=*/true);
    return next_b;
}

void CPC::out_handler(word address, byte value) {
    write_port(address, value, 0);
}

void CPC::timed_out_handler(word address, byte value, OutputCycle cycle) {
    const bool defer_fdc_write = cycle != OutputCycle::Register && is_fdc_write_port(address);
    if (cycle == OutputCycle::Immediate && !defer_fdc_write) {
        out_handler(address, value);
        return;
    }
    // Register OUT and block OUT reach the CRTC on opposite sides of
    // the regular horizontal compare within this character.
    const byte video_dot = cycle == OutputCycle::Immediate ? 0 :
        cycle == OutputCycle::Register ? CRTC::LateVideoWriteDot : CRTC::EarlyVideoWriteDot;
    write_port(address, value, video_dot, defer_fdc_write);
}

void CPC::write_port(word address, byte value, byte video_dot, bool defer_fdc_write, bool crtc_already_written) {
#ifdef ANYCPC_Z80_TRACE
    if (!defer_fdc_write) {
        z80_trace::port_write(address, value, video_dot, FDC::clock_t_states);
    }
#endif

    // ************************     gate array
    if ((address & 0xC000) == 0x4000) {
        switch (value >> 6) {
            case 0:
                // ************     select which pen is to have its colour changed
                GateArray::border_col_selection = ((value & 16) == 16);
                GateArray::pen_number = (value & 31);
                break;

            case 1:
                // ************     select colour for currently selected pen. (from hardware colour palette)
                GateArray::set_palette_colour(
                    GateArray::border_col_selection ? 16 : GateArray::pen_number, value);
                break;

            case 2:
                // ************     select screen
                GateArray::rom_config = value;
                CRTC::write_screen_mode(value & 3, video_dot);
                GateArray::upper_disabled = (value & 8);
                GateArray::os_disabled = (value & 4);
                if (value & 0x10) {
                    Z80::interrupt_pending = 0;
                    GateArray::sl_count = 0;
                }
                GateArray::arrange_access_blocks();
                break;
        }
    }

    // ************************     ram paging
    if (!(address & 0x8000)) {
        if ((value >> 6) == 3) {
            GateArray::selected_bank = (((value & 56) >> 1) & selected_bank_mask);
            GateArray::ram_banking =((value & 7) & ram_banking_mask);
            GateArray::arrange_access_blocks();
        }
    }

    // ************************     crtc
    if (!(address & 0x4000)) {
        switch (address & 0x0300) {
            case 0x0000: // select crtc register
                CRTC::select_register(value);
                break;

            case 0x0100: // write to crtc register
                if (!crtc_already_written) {
                    CRTC::write_timed_register(CRTC::selected_register, value, video_dot);
                }
                break;
        }
    }

    // ************************     rom select
    if (!(address & 0x2000)) {
        GateArray::expansions_rom = (value & 0x0F);
        GateArray::arrange_access_blocks();
    }

    // ************************     centronics data (printer select)
    if (!(address & 0x1000)) {
        Printer::send_byte(value);
    }

    // ************************     ppi
    if (!(address & 0x0800)) {
        write_ppi_register(static_cast<byte>((address >> 8) & 0x03), value);
    }

    // Immediate and block OUT latch the FDC write at the end of the I/O cycle.
    // Any other devices selected by the same address have already been written.
    if (defer_fdc_write) {
        pending_fdc_write_port = address;
        pending_fdc_write_value = value;
    } else {
        write_fdc_port(address, value);
    }
}

void CPC::write_fdc_port(word address, byte value) {
    if (is_fdc_motor_port(address)) {
        FDC::motor_control(value & 1);
    } else if (is_fdc_register_port(address) && (address & 1)) {
        FDC::write_fdc_data(value);
    }
}

void CPC::update_states(int t_states) {
    if (!pending_fdc_write_port) {
        advance_components(t_states, t_states);
        return;
    }

    constexpr int io_t_states = 4;
    advance_components(t_states, io_t_states);
    const word port = *pending_fdc_write_port;
    pending_fdc_write_port.reset();
#ifdef ANYCPC_Z80_TRACE
    z80_trace::port_write(port, pending_fdc_write_value, 0, FDC::clock_t_states);
#endif
    write_fdc_port(port, pending_fdc_write_value);
    FDC::update_states(t_states - io_t_states);
}

void CPC::advance_components(int t_states, int fdc_t_states) {
    // update cpc
    cycle_timer_cycles += t_states;
    cycle_count -= t_states;

    // update periphery
    CRTC::update_states(t_states);
    Tape::update_states(t_states);
    FDC::update_states(fdc_t_states);
    PSG8912::update_states(t_states);
}

bool CPC::submit_frame_audio() {
    if (is_emulation_throttled() && PSG8912::buf_size > 0) {
        // OpenAL is the clock for percentage-controlled modes.
        if (!are_wave_buffers_processed()) return false;
        requeue_wave_buffers(PSG8912::buf_size);
    }

    // Insane mode discards the generated audio and runs unthrottled.
    PSG8912::rewind_buffer();
    return true;
}

void CPC::wait_for_frame_audio() {
    do {
        wait_for_emulation_event();
        process_pending_commands(false);
    } while (emulation_running && !submit_frame_audio());
}

bool CPC::complete_frame() {
    ++fps_counter;
    render(RenderModeFrame);
    frame_completed = 0;

    if (cycle_count >= 1) {
        return true;
    }
    cycle_count += CpcClock::PalFrameTStates;

    // Sample host-time statistics at the frame boundary.
    const std::int64_t now_us = get_microseconds();
    if (now_us - last_fps_update_us >= 990000) {
        last_fps_update_us = now_us;
        disp_fps_counter = fps_counter;
        disp_emulation_speed = static_cast<int>(round((cycle_timer_cycles * 100.0) / CpcClock::PlaybackCpuHz));
        fps_counter = 0;
        cycle_timer_cycles = 0;
    }

    return submit_frame_audio();
}

inline bool CPC::execute_instruction() {
    Z80::execute();
    const bool pause_after_instruction =
        execution_mode == ExecutionMode::StepInto ||
        (execution_mode == ExecutionMode::StepOver && step_over_completed()) ||
        (execution_mode == ExecutionMode::StepOut && step_out_completed()) ||
        Debugger::is_breakpoint(reg_PC);

    if (!emulation_running) {
        return true;
    }

    const bool audio_ready = !frame_completed || complete_frame();
    // Honor a completed step or breakpoint before handling queued commands.
    if (pause_after_instruction) {
        pause();
    }
    return audio_ready;
}

void CPC::execute() {
    while (emulation_running) {
        process_pending_commands(execution_mode == ExecutionMode::Paused);

        if (!emulation_running || execution_mode == ExecutionMode::Paused) {
            continue;
        }

        // Debugger commands are processed at a stable Z80 instruction boundary.
        if (!execute_instruction()) {
            wait_for_frame_audio();
        }
    }
}

bool CPC::step_over_completed() {
    if (execution_mode != ExecutionMode::StepOver || !Debugger::stepover) {
        return false;
    }

    return reg_PC == Debugger::bp_break_at_pc ||
           (Debugger::_jpjr && reg_SP == Debugger::bp_stepover_sp) ||
           (Debugger::_ret && reg_SP > Debugger::bp_stepover_sp);
}

bool CPC::step_out_completed() {
    if (execution_mode != ExecutionMode::StepOut ||
        !Debugger::stepout || !Debugger::_ret) {
        return false;
    }

    return reg_SP >= Debugger::bp_stepover_sp;
}

void CPC::process_autotype() {
    if (autotype_counter == 0) {
        int cpckey = autotype_text[autotype_pos];
        if (autotype_release) {
            Keyboard::matrix[37 >> 4] |= keyboard_matrix_bit_masks[37 & 7]; // SHIFT release
            Keyboard::matrix[39 >> 4] |= keyboard_matrix_bit_masks[39 & 7]; // CTRL release
            int value = Keyboard::atkeys[cpckey].key;
            Keyboard::matrix[value >> 4] |= keyboard_matrix_bit_masks[value & 7];
            autotype_release = false;
            autotype_counter = AutoTypeDelayRelease;
            autotype_pos++;
            if (autotype_pos == autotype_text.size()) {
                autotype = false;
            }
        } else {
            int value = Keyboard::atkeys[cpckey].alt_key;
            Keyboard::matrix[value >> 4] &= ~keyboard_matrix_bit_masks[value & 7];
            value = Keyboard::atkeys[cpckey].key;
            Keyboard::matrix[value >> 4] &= ~keyboard_matrix_bit_masks[value & 7];
            autotype_release = true;
            autotype_counter = AutoTypeDelayType;
        }
    }
}
