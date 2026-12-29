#ifndef EMULATIONUISTATE_HPP
#define EMULATIONUISTATE_HPP

#include "CPC.hpp"
#include "DebuggerSnapshot.hpp"
#include "DebuggerDisassemblySettings.hpp"
#include "DebuggerInstructionResult.hpp"
#include "EmulationTypes.hpp"

#include <array>
#include <optional>
#include <string>

struct EmulationUiState {
    CPC::ExecutionMode execution_mode = CPC::ExecutionMode::Paused;
    bool disk_a_inserted = false;
    bool disk_b_inserted = false;
    std::array<bool, 2> disk_write_protected{};
    ModelType model_type = ModelType::CPC464;
    ComputerBrand computer_brand = ComputerBrand::Amstrad;
    MemorySize memory_size = MemorySize::K128;
    MonitorType monitor_type = MonitorType::Green;
    MonitorSettings monitor_settings;
    EmulationSpeedSettings emulation_speed_settings;
    DebuggerDisassemblySettings debugger_disassembly_settings;
    std::optional<DebuggerInstructionResult> debugger_instruction_result;
    bool tape_inserted = false;
    bool tape_play_pressed = false;
    std::string printer_filename;
    bool printer_online = false;
    DebuggerSnapshot debugger;
    bool gdb_attached = false;
};

#endif // EMULATIONUISTATE_HPP
