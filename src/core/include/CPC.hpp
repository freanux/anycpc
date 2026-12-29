#ifndef _AMSTRAD_HPP_
#define _AMSTRAD_HPP_

#include "Interface.hpp"
#include "SoundController.hpp"
#include "Memory.hpp"
#include "Debugger.hpp"
#include "DebuggerSnapshot.hpp"
#include "Z80.hpp"
#include "GateArray.hpp"
#include "PPI8255.hpp"
#include "CRTC.hpp"
#include "VDU.hpp"
#include "FDC.hpp"
#include "PSG8912.hpp"
#include "Keyboard.hpp"
#include "Tape.hpp"
#include "Printer.hpp"
#include "DSK.hpp"

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

class CPC
    : protected Interface, public SoundController, public Memory, public Debugger,
      public GateArray, public PPI8255, public Z80, public VDU, public CRTC,
      public FDC, public PSG8912, public Keyboard, public Tape, public Printer
{
private:
    CPC(const CPC&);
    CPC& operator=(const CPC&);

    Interface& get_interface();
    SoundController& get_sound_controller();
    Memory& get_memory();
    Debugger& get_debugger();
    GateArray& get_gatearray();
    PPI8255& get_ppi8255();
    Z80& get_z80();
    VDU& get_vdu();
    CRTC& get_crtc();
    FDC& get_fdc();
    PSG8912& get_psg8912();
    Keyboard& get_keyboard();
    Tape& get_tape();
    Printer& get_printer();

public:
    enum class MemoryType {
        Mem64k = 0,
        Mem128k,
        Mem576k
    };

    enum class TVSystem {
        PAL = 0,
        NTSC
    };

    enum class ExecutionMode {
        Running,
        Paused,
        StepInto,
        StepOver,
        StepOut
    };

    enum class SliceStop {
        BudgetExhausted,
        Paused,
        AudioPending,
        Stopped
    };

    struct SliceResult {
        std::size_t instructions;
        uint64_t elapsed_t_states;
        SliceStop stop;
    };

    CPC();
    virtual ~CPC();

    void run();
    // The host handles commands between calls. A zero budget makes no progress.
    SliceResult run_slice(std::size_t instruction_budget);
    void quit();
    void resume();
    void pause();
    void step_into(CpcDebug::StepBreakpointPolicy policy = CpcDebug::StepBreakpointPolicy::Check);
    void step_over();
    void step_out();
    void reset();
    void set_memory_type(MemoryType type);
    MemoryType get_memory_type() const;
    void set_tv_system(TVSystem system);
    TVSystem get_tv_system() const;
    void start_autotype(const char *text);
    void stop_autotype();
    bool is_autotype_active() const;
    std::vector<byte> save_snapshot(int memory_kb);
    void load_snapshot(const std::vector<byte>& snapshot);
    void load_binary(const std::vector<byte>& data, word address);
    ExecutionMode get_execution_mode() const;
    uint64_t get_t_state() const;

    // Call on the emulation owner thread at an instruction boundary.
    CpcDebug::CpuState debug_cpu_state();
    // PC writes preserve the HALT latch and do not execute a guest instruction.
    CpcDebug::Error debug_write_register(CpcDebug::Register reg, uint32_t value);
    CpcDebug::Mapping debug_mapping() const;
    CpcDebug::Error debug_read_memory(CpcDebug::LogicalAddress address, std::size_t size,
                                     std::vector<byte>& data) const;
    CpcDebug::Error debug_read_memory(CpcDebug::PhysicalAddress address, std::size_t size,
                                     std::vector<byte>& data) const;
    CpcDebug::Error debug_write_memory(CpcDebug::LogicalAddress address, const std::vector<byte>& data,
                                      CpcDebug::LogicalWrite target = CpcDebug::LogicalWrite::VisibleRam);
    CpcDebug::Error debug_write_memory(CpcDebug::PhysicalAddress address, const std::vector<byte>& data);
    CpcDebug::Error debug_set_physical_breakpoint(CpcDebug::PhysicalAddress address, bool enabled);
    CpcDebug::Error debug_set_logical_breakpoint(CpcDebug::Session session, CpcDebug::LogicalAddress address,
                                                bool enabled,
                                                CpcDebug::LogicalBreakpointOrder order =
                                                    CpcDebug::LogicalBreakpointOrder::Append);
    void debug_clear_resume_bypass();
    void debug_clear_logical_breakpoints(CpcDebug::Session session);
    static constexpr std::size_t MaxWatchpoints = 64;
    CpcDebug::Error debug_set_watchpoint(CpcDebug::Session session, CpcDebug::WatchpointType type,
                                        CpcDebug::LogicalAddress address, std::size_t size, bool enabled);
    void debug_clear_watchpoints(CpcDebug::Session session);
    std::optional<CpcDebug::StopEvent> debug_last_stop() const;

protected:
    static const int DebuggerDisassemblyLineCount = 18;
    static const int DebuggerStackLineCount = 18;
    static const int DebuggerHexdumpLineCount = 8;

    struct BeamPosition {
        int x;
        int y;
    };

    int disp_fps_counter;
    int disp_emulation_speed;

    BeamPosition get_beam_position() const;
    DebuggerSnapshot create_debugger_snapshot(word disassembly_address, int disassembly_line_count,
                                              word stack_address, int stack_line_count,
                                              word hexdump_address, int hexdump_line_count,
                                              const DebuggerDiscViewState& disc_view);
    bool disassembly_contains_address(word first_address, word address, int line_count);
    bool stack_contains_address(word first_address, word address, int line_count);
    word previous_disassembly_address(word address);
    word next_disassembly_address(word address);
    void write_ppi_register(byte reg, byte value);
    void set_rom_disabled(bool lower_rom, bool disabled);
    void set_tape_motor(bool on);
    void set_tape_block(int block);
    void set_fdc_motor(bool on);
    virtual void process_pending_commands(bool wait) = 0;
    virtual bool is_emulation_throttled() const = 0;
    virtual void wait_for_emulation_event() = 0;
    virtual void state_changed() {}

private:
    struct BreakpointMatch {
        std::optional<CpcDebug::Session> session;
        uint64_t revision;
    };

    struct BreakpointBypass {
        word pc;
        word bank;
        BreakpointMatch match;
    };

    enum class InstructionResult { Executed, AudioPending, BreakpointBeforeFetch };

    bool emulation_running;
    bool slice_audio_pending = false;
    bool step_into_ignores_breakpoints = false;
    ExecutionMode execution_mode;
    MemoryType memory_type;
    TVSystem tv_system;
    byte selected_bank_mask;
    byte ram_banking_mask;
    byte setting_50hz;
    int cycle_count;
    uint64_t cycle_timer_cycles;
    int fps_counter;
    std::int64_t last_fps_update_us = 0;
    bool autotype;
    size_t autotype_pos;
    bool autotype_release;
    int autotype_counter;
    std::optional<word> pending_fdc_write_port;
    byte pending_fdc_write_value = 0;

    std::optional<CpcDebug::StopEvent> last_debug_stop;
    std::optional<BreakpointBypass> breakpoint_bypass;
    std::map<word, std::vector<BreakpointMatch>> logical_breakpoints;
    uint64_t logical_breakpoint_revision = 0;

    std::string autotype_text;

    // Z80
    virtual byte in_handler(word address);
    byte block_in_handler(word address, int elapsed_t_states) override;
    byte block_out_handler(int elapsed_t_states) override;
    virtual void out_handler(word address, byte value);
    void timed_out_handler(word address, byte value, OutputCycle cycle) override;
    virtual void update_states(int t_states);

    void restore_snapshot_cpu(const std::vector<byte>& snapshot);
    void restore_snapshot_gate_array(const std::vector<byte>& snapshot, int memory_kb);
    void restore_snapshot_crtc(const std::vector<byte>& snapshot);
    void restore_snapshot_ppi(const std::vector<byte>& snapshot);
    void restore_snapshot_psg(const std::vector<byte>& snapshot);

    // internal
    void apply_port_c_outputs(bool direct_write);
    void write_ay_bus(byte value);
    void write_port(word address, byte value, byte video_dot, bool defer_fdc_write = false,
                    bool crtc_already_written = false);
    void write_fdc_port(word address, byte value);
    void advance_components(int t_states, int fdc_t_states);
    void load_roms();
    void execute();
    InstructionResult execute_instruction();
    bool stop_at_breakpoint(bool before_fetch);
    bool has_execution_breakpoints() const;
    [[gnu::cold]] void check_instruction_stop();
    void report_debug_stop(CpcDebug::StopReason reason, std::optional<CpcDebug::Session> session = std::nullopt,
                           std::optional<CpcDebug::WatchpointHit> hit = std::nullopt);
    bool complete_frame();
    void wait_for_frame_audio();
    bool submit_frame_audio();
    bool step_over_completed();
    bool step_out_completed();
    void process_autotype();
};

#endif
