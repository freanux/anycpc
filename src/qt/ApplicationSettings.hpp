#ifndef APPLICATIONSETTINGS_HPP
#define APPLICATIONSETTINGS_HPP

#include <QSettings>

#include "EmulationTypes.hpp"
#include "CRTC.hpp"
#include "DebuggerDisassemblySettings.hpp"
#include "KeyboardMapping.hpp"
#include "JoystickConfiguration.hpp"
#include "MediaSource.hpp"
#include "RomSource.hpp"

#include <array>

class ApplicationSettings final
{
public:
    ApplicationSettings();

    MediaSource disk_source(int drive) const;
    void set_disk_source(int drive, const MediaSource& source);
    QString disk_directory(int drive) const;
    void set_disk_directory(int drive, const QString& directory);
    bool disk_write_protected(int drive) const;
    void set_disk_write_protected(int drive, bool enabled);

    MediaSource tape_source() const;
    void set_tape_source(const MediaSource& source);
    QString tape_directory() const;
    void set_tape_directory(const QString& directory);

    QString printer_output_file() const;
    void set_printer_output_file(const QString& filename);
    QString printer_directory() const;
    void set_printer_directory(const QString& directory);
    bool printer_online() const;
    void set_printer_online(bool enabled);
    bool digiblaster_enabled() const;
    void set_digiblaster_enabled(bool enabled);

    ModelType model_type() const;
    void set_model_type(ModelType model);
    MachineConfiguration machine_configuration(ModelType model) const;
    void set_custom_configuration(const MachineConfiguration& configuration);

    std::array<RomSource, 17> rom_sources() const;
    QString rom_directory() const;
    void set_rom_directory(const QString& directory);

    KeyboardConfiguration keyboard_configuration() const;
    void set_keyboard_configuration(const KeyboardConfiguration& configuration);

    JoystickConfigurations joystick_configurations() const;
    void set_joystick_configurations(const JoystickConfigurations& configurations);

    MonitorType monitor_type() const;
    void set_monitor_type(MonitorType type);

    ComputerBrand computer_brand() const;
    void set_computer_brand(ComputerBrand brand);

    MemorySize memory_size() const;

    CRTC::Type crtc_type() const;
    void set_crtc_type(CRTC::Type type);

    MonitorSettings monitor_settings() const;
    void set_monitor_settings(const MonitorSettings& monitor_settings);

    EmulationSpeedSettings emulation_speed_settings() const;
    void set_emulation_speed_settings(
        const EmulationSpeedSettings& speed_settings);

    DebuggerDisassemblySettings debugger_disassembly_settings() const;
    void set_debugger_disassembly_settings(
        const DebuggerDisassemblySettings& debugger_settings);
    QString breakpoint_directory() const;
    void set_breakpoint_directory(const QString& directory);
    uint16_t gdb_port() const;
    void set_gdb_port(uint16_t port);

    bool resizable_window() const;
    void set_resizable_window(bool enabled);
    bool fullscreen() const;
    void set_fullscreen(bool enabled);
    bool fullscreen_fit_to_screen() const;
    void set_fullscreen_fit_to_screen(bool enabled);
    bool hide_menu_bar_in_fullscreen() const;
    void set_hide_menu_bar_in_fullscreen(bool enabled);
    bool hide_status_bar_in_fullscreen() const;
    void set_hide_status_bar_in_fullscreen(bool enabled);
    bool hide_mouse_pointer() const;
    void set_hide_mouse_pointer(bool enabled);

    QString binary_directory() const;
    void set_binary_directory(const QString& directory);
    unsigned int binary_load_address() const;
    void set_binary_load_address(unsigned int address);

    QString filename() const;

private:
    QSettings settings;
    void write_rom_sources(const std::array<RomSource, 17>& sources);
    void write_memory_size(MemorySize size);

    static QString configuration_file_path();
    MediaSource media_source(const QString& key) const;
    void set_media_source(const QString& key, const MediaSource& source);
};

#endif // APPLICATIONSETTINGS_HPP
