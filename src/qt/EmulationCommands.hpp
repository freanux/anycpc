#ifndef EMULATIONCOMMANDS_HPP
#define EMULATIONCOMMANDS_HPP

#include "CommandQueue.hpp"
#include "CpcDebug.hpp"
#include "CRTC.hpp"
#include "DebuggerDiscView.hpp"
#include "DebuggerDisassemblySettings.hpp"
#include "DebuggerMemoryView.hpp"
#include "EmulationTypes.hpp"
#include "GdbController.hpp"
#include "KeyboardMapping.hpp"
#include "JoystickConfiguration.hpp"
#include "MediaSource.hpp"
#include "RomSource.hpp"
#include "Types.hpp"

#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <utility>
#include <vector>

enum class EmulationCommand {
    GdbAttach,
    GdbRequest,
    GdbDisconnect,
    ReleaseAllKeys,
    RefreshDisplay,
    Shutdown,
    Run,
    Pause,
    StepInto,
    StepOver,
    StepOut,
    DebuggerNavigate,
    DebuggerToggleBreakpoint,
    DebuggerClearBreakpoints,
    DebuggerSaveBreakpoints,
    DebuggerLoadBreakpoints,
    DebuggerSetZ80Register,
    DebuggerSetCRTCRegister,
    DebuggerSetPSGRegister,
    DebuggerSetPPIRegister,
    DebuggerSetGateArrayPalette,
    DebuggerSetGateArrayMode,
    DebuggerSetRomDisabled,
    DebuggerSetTapeMotor,
    DebuggerSetTapeBlock,
    DebuggerSetFDCMotor,
    DebuggerSetDisassemblySettings,
    DebuggerAssembleInstruction,
    DebuggerFindInstruction,
    DebuggerSetDisassemblyLineCount,
    DebuggerSetStackAddress,
    DebuggerSetStackLineCount,
    DebuggerSetHexdumpAddress,
    DebuggerSetHexdumpLineCount,
    DebuggerWriteMemoryByte,
    DebuggerWriteDiscByte,
    DebuggerFindMemory,
    DebuggerSaveMemory,
    DebuggerLoadMemory,
    DebuggerSetMemoryView,
    DebuggerSetDiscView,
    Reset,
    LoadSnapshot,
    SaveSnapshot,
    LoadBinary,
    SaveScreenshot,
    SaveRawScreenshot,
    OpenPrinterFile,
    FlushPrinterFile,
    ClosePrinterFile,
    SetPrinterOnline,
    SetDigiBlaster,
    InsertDisk,
    InsertBlankDisk,
    EjectDisk,
    SetDiskWriteProtected,
    InsertTape,
    EjectTape,
    PlayTape,
    StopTape,
    RewindTape,
    StartAutotype,
    StopAutotype,
    SetKeyboardConfiguration,
    SetJoystickConfigurations,
    RefreshJoysticks,
    PollJoysticks,
    SetMachineConfiguration,
    SetComputerBrand,
    SetMonitorType,
    SetMonitorSettings,
    SetEmulationSpeed,
};

/* ---- */

struct CommandParameterGdbConnection : CommandParameter {
    explicit CommandParameterGdbConnection(std::shared_ptr<GdbRsp::Connection> connection)
        : connection(std::move(connection)) {}
    std::shared_ptr<GdbRsp::Connection> connection;
};

struct CommandParameterGdbRequest final : CommandParameterGdbConnection {
    CommandParameterGdbRequest(std::shared_ptr<GdbRsp::Connection> connection, GdbRsp::Request request)
        : CommandParameterGdbConnection(std::move(connection)), request(std::move(request)) {}
    GdbRsp::Request request;
};

enum class DebuggerNavigation {
    FollowPC,
    PreviousInstruction,
    NextInstruction,
    PreviousPage,
    NextPage,
    GotoAddress
};

struct CommandParameterDebuggerNavigate final : CommandParameter {
    explicit CommandParameterDebuggerNavigate(DebuggerNavigation navigation, word address = 0)
        : navigation(navigation), address(address) { }

    DebuggerNavigation navigation;
    word address;
};

struct CommandParameterDebuggerBreakpoint final : CommandParameter {
    explicit CommandParameterDebuggerBreakpoint(word address) : address(address) { }
    word address;
};

struct CommandParameterDebuggerBreakpointFile final : CommandParameter {
    explicit CommandParameterDebuggerBreakpointFile(std::string filename)
        : filename(std::move(filename)) { }
    std::string filename;
};

struct CommandParameterDebuggerZ80Register final : CommandParameter {
    CommandParameterDebuggerZ80Register(CpcDebug::Register reg, word value)
        : reg(reg), value(value) { }

    CpcDebug::Register reg;
    word value;
};

struct CommandParameterDebuggerPeripheralRegister final : CommandParameter {
    CommandParameterDebuggerPeripheralRegister(byte reg, byte value)
        : reg(reg), value(value) { }

    byte reg;
    byte value;
};

struct CommandParameterDebuggerGateArrayPalette final : CommandParameter {
    CommandParameterDebuggerGateArrayPalette(byte pen, byte colour)
        : pen(pen), colour(colour) { }

    byte pen;
    byte colour;
};

struct CommandParameterDebuggerGateArrayMode final : CommandParameter {
    explicit CommandParameterDebuggerGateArrayMode(byte mode) : mode(mode) { }
    byte mode;
};

enum class DebuggerRom {
    Lower,
    Upper
};

struct CommandParameterDebuggerRomDisabled final : CommandParameter {
    CommandParameterDebuggerRomDisabled(DebuggerRom rom, bool disabled)
        : rom(rom), disabled(disabled) { }

    DebuggerRom rom;
    bool disabled;
};

struct CommandParameterDebuggerTapeMotor final : CommandParameter {
    explicit CommandParameterDebuggerTapeMotor(bool on) : on(on) { }
    bool on;
};

struct CommandParameterDebuggerTapeBlock final : CommandParameter {
    explicit CommandParameterDebuggerTapeBlock(int block) : block(block) { }
    int block;
};

struct CommandParameterDebuggerFDCMotor final : CommandParameter {
    explicit CommandParameterDebuggerFDCMotor(bool on) : on(on) { }
    bool on;
};

struct CommandParameterDebuggerDisassemblySettings final : CommandParameter {
    explicit CommandParameterDebuggerDisassemblySettings(
        DebuggerDisassemblySettings settings)
        : settings(settings) { }

    DebuggerDisassemblySettings settings;
};

struct CommandParameterDebuggerInstruction final : CommandParameter {
    CommandParameterDebuggerInstruction(word address, std::string instruction)
        : address(address), instruction(std::move(instruction)) { }

    word address;
    std::string instruction;
};

struct CommandParameterDebuggerLineCount final : CommandParameter {
    explicit CommandParameterDebuggerLineCount(int line_count) : line_count(line_count) { }
    int line_count;
};

struct CommandParameterDebuggerStackAddress final : CommandParameter {
    explicit CommandParameterDebuggerStackAddress(word address) : address(address) { }
    word address;
};

struct CommandParameterDebuggerStackLineCount final : CommandParameter {
    explicit CommandParameterDebuggerStackLineCount(int line_count) : line_count(line_count) { }
    int line_count;
};

struct CommandParameterDebuggerHexdumpAddress final : CommandParameter {
    explicit CommandParameterDebuggerHexdumpAddress(word address) : address(address) { }
    word address;
};

struct CommandParameterDebuggerHexdumpLineCount final : CommandParameter {
    explicit CommandParameterDebuggerHexdumpLineCount(int line_count) : line_count(line_count) { }
    int line_count;
};

struct CommandParameterDebuggerMemoryByte final : CommandParameter {
    CommandParameterDebuggerMemoryByte(word address, byte value)
        : address(address), value(value) { }

    word address;
    byte value;
};

struct CommandParameterDebuggerDiscByte final : CommandParameter {
    CommandParameterDebuggerDiscByte(int drive, int side, int track,
                                     std::size_t offset, byte value)
        : drive(drive), side(side), track(track), offset(offset), value(value) { }

    int drive;
    int side;
    int track;
    std::size_t offset;
    byte value;
};

struct CommandParameterDebuggerFindMemory final : CommandParameter {
    CommandParameterDebuggerFindMemory(std::vector<byte> pattern, word after_address)
        : pattern(std::move(pattern)), after_address(after_address) { }
    std::vector<byte> pattern;
    word after_address;
};

struct CommandParameterDebuggerSaveMemory final : CommandParameter {
    CommandParameterDebuggerSaveMemory(std::string filename, word from, word to)
        : filename(std::move(filename)), from(from), to(to) { }
    std::string filename;
    word from;
    word to;
};

struct CommandParameterDebuggerLoadMemory final : CommandParameter {
    CommandParameterDebuggerLoadMemory(std::vector<byte> data, word address)
        : data(std::move(data)), address(address) { }
    std::vector<byte> data;
    word address;
};

struct CommandParameterDebuggerMemoryView final : CommandParameter {
    explicit CommandParameterDebuggerMemoryView(DebuggerMemoryViewState state)
        : state(std::move(state)) { }
    DebuggerMemoryViewState state;
};

struct CommandParameterDebuggerDiscView final : CommandParameter {
    explicit CommandParameterDebuggerDiscView(DebuggerDiscViewState state)
        : state(std::move(state)) { }
    DebuggerDiscViewState state;
};

/* ---- */

struct CommandParameterDisk : CommandParameter {
    CommandParameterDisk(int drive) : drive(drive) { }
    int drive;
};

struct CommandParameterLoadSnapshot final : CommandParameter {
    explicit CommandParameterLoadSnapshot(std::vector<byte> data)
        : data(std::move(data)) { }
    std::vector<byte> data;
};

struct CommandParameterSaveSnapshot final : CommandParameter {
    CommandParameterSaveSnapshot(std::string filename, int memory_kb)
        : filename(std::move(filename)), memory_kb(memory_kb) { }
    std::string filename;
    int memory_kb;
};

struct CommandParameterLoadBinary final : CommandParameter {
    CommandParameterLoadBinary(std::vector<byte> data, word address)
        : data(std::move(data)), address(address) { }
    std::vector<byte> data;
    word address;
};

struct CommandParameterSaveScreenshot final : CommandParameter {
    explicit CommandParameterSaveScreenshot(std::string filename)
        : filename(std::move(filename)) { }

    std::string filename;
};

struct CommandParameterOpenPrinterFile final : CommandParameter {
    CommandParameterOpenPrinterFile(std::string filename, bool append)
        : filename(std::move(filename)), append(append) { }

    std::string filename;
    bool append;
};

struct CommandParameterPrinterOnline final : CommandParameter {
    explicit CommandParameterPrinterOnline(bool online) : online(online) { }
    bool online;
};

struct CommandParameterDigiBlaster final : CommandParameter {
    explicit CommandParameterDigiBlaster(bool enabled) : enabled(enabled) { }
    bool enabled;
};

enum class BlankDiskGeometry {
    SingleSided40Tracks,
    DoubleSided40Tracks,
    SingleSided80Tracks,
    DoubleSided80Tracks
};

struct CommandParameterInsertBlankDisk final : CommandParameterDisk {
    CommandParameterInsertBlankDisk(int drive, std::string filename,
                                    BlankDiskGeometry geometry, bool format_disk)
        : CommandParameterDisk(drive), filename(std::move(filename)),
          geometry(geometry), format_disk(format_disk) { }

    std::string filename;
    BlankDiskGeometry geometry;
    bool format_disk;
};

struct CommandParameterInsertDisk final : CommandParameterDisk {
    CommandParameterInsertDisk(int drive, MediaSource source, bool write_protected = false)
        : CommandParameterDisk(drive), source(std::move(source)),
          memory_image(false), write_protected(write_protected) { }
    CommandParameterInsertDisk(int drive, MediaSource source, std::vector<byte> data)
        : CommandParameterDisk(drive), source(std::move(source)), data(std::move(data)),
          memory_image(true), write_protected(true) { }
    MediaSource source;
    std::vector<byte> data;
    bool memory_image;
    bool write_protected;
};

struct CommandParameterEjectDisk final : CommandParameterDisk {
    CommandParameterEjectDisk(int drive) : CommandParameterDisk(drive) { }
};

struct CommandParameterDiskWriteProtected final : CommandParameterDisk {
    CommandParameterDiskWriteProtected(int drive, bool write_protected)
        : CommandParameterDisk(drive), write_protected(write_protected) { }
    bool write_protected;
};

/* ---- */

struct CommandParameterInsertTape final : CommandParameter {
    CommandParameterInsertTape(MediaSource source)
        : source(std::move(source)), memory_image(false) { }
    CommandParameterInsertTape(MediaSource source, std::vector<byte> data)
        : source(std::move(source)), data(std::move(data)), memory_image(true) { }
    MediaSource source;
    std::vector<byte> data;
    bool memory_image;
};

/* ---- */

struct CommandParameterMonitorType final : CommandParameter {
    CommandParameterMonitorType(MonitorType monitor_type) : monitor_type(monitor_type) { }
    MonitorType monitor_type;
};

struct CommandParameterComputerBrand final : CommandParameter {
    explicit CommandParameterComputerBrand(ComputerBrand brand) : brand(brand) { }
    ComputerBrand brand;
};

struct CommandParameterMachineConfiguration final : CommandParameter {
    explicit CommandParameterMachineConfiguration(MachineConfiguration configuration, bool user_edit = false)
        : configuration(std::move(configuration)), user_edit(user_edit) { }
    MachineConfiguration configuration;
    bool user_edit;
};

struct CommandParameterReset final : CommandParameter {
    explicit CommandParameterReset(CRTC::Type crtc_type,
                                   std::optional<MachineConfiguration> configuration = std::nullopt)
        : crtc_type(crtc_type), configuration(std::move(configuration)) { }
    CRTC::Type crtc_type;
    std::optional<MachineConfiguration> configuration;
};

struct CommandParameterMonitorSettings final : CommandParameter {
    explicit CommandParameterMonitorSettings(MonitorSettings settings)
        : settings(settings) { }
    MonitorSettings settings;
};

/* ---- */

struct CommandParameterEmulationSpeed final : CommandParameter {
    explicit CommandParameterEmulationSpeed(EmulationSpeedSettings settings)
        : settings(settings) { }
    EmulationSpeedSettings settings;
};

/* ---- */

struct CommandParameterAutotype final : CommandParameter {
    explicit CommandParameterAutotype(std::string text) : text(std::move(text)) { }
    std::string text;
};

struct CommandParameterKeyboardConfiguration final : CommandParameter {
    explicit CommandParameterKeyboardConfiguration(
        KeyboardConfiguration configuration)
        : configuration(std::move(configuration)) { }
    KeyboardConfiguration configuration;
};

struct CommandParameterJoystickConfigurations final : CommandParameter {
    explicit CommandParameterJoystickConfigurations(
        JoystickConfigurations configurations)
        : configurations(std::move(configurations)) { }
    JoystickConfigurations configurations;
};


/* ---- */

using EmulationMessage = CommandMessage<EmulationCommand>;
using EmulationCommandQueue = CommandQueue<EmulationCommand>;

#endif // EMULATIONCOMMANDS_HPP
