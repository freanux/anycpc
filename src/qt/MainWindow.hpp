#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QSize>
#include <QStringList>

#include "ApplicationSettings.hpp"
#include "CpcFrameExchange.hpp"
#include "CpcInputQueue.hpp"
#include "EmulationCommands.hpp"
#include "EmulationRuntimeStatus.hpp"
#include "EmulationUiState.hpp"
#include "MessageBoxRequest.hpp"

#include <optional>
#include <array>
#include <string>
#include <vector>

QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
}
QT_END_NAMESPACE

namespace GdbRsp { class TcpServer; }

class CpcDisplayWindow;
class CpcDisplayRenderer;
class DebuggerWindow;
class QKeyEvent;
class QWidget;
class EmulationThread;
class QDialog;
class QFrame;
class QLabel;
class QPlainTextEdit;
class JoystickConfigurationDialog;

struct ArchiveMember {
    std::string filename;
    std::vector<byte> data;
};

struct MenuActions {
    QAction *insert_disc_a = nullptr;
    QAction *insert_blank_disc_a = nullptr;
    QAction *remove_disc_a = nullptr;
    QAction *write_protected_disc_a = nullptr;
    QAction *insert_disc_b = nullptr;
    QAction *insert_blank_disc_b = nullptr;
    QAction *remove_disc_b = nullptr;
    QAction *write_protected_disc_b = nullptr;
    QAction *emulation_go = nullptr;
    QAction *emulation_break = nullptr;
    QAction *gdb_start = nullptr;
    QAction *gdb_stop = nullptr;
    QAction *debug_step_into = nullptr;
    QAction *debug_step_over = nullptr;
    QAction *debug_step_out = nullptr;
    QAction *debug_jump_to_pc = nullptr;
    QAction *debug_go_to_address = nullptr;
    QAction *debug_inline_assembler = nullptr;
    QAction *debug_find_instruction = nullptr;
    QAction *debug_toggle_breakpoint = nullptr;
    QAction *debug_clear_breakpoints = nullptr;
    QAction *debug_save_breakpoints = nullptr;
    QAction *debug_load_breakpoints = nullptr;
    QAction *debug_disassemble_z80 = nullptr;
    QAction *debug_disassemble_8080 = nullptr;
    QAction *debug_disassembly_capital = nullptr;
    QAction *debug_disassembly_use_db = nullptr;
    QAction *emulation_speed = nullptr;
    QAction *insane_mode = nullptr;
    QAction *resizable_window = nullptr;
    QAction *hide_mouse_pointer = nullptr;
    QAction *reset = nullptr;
    QAction *load_snapshot = nullptr;
    QAction *load_binary = nullptr;
    std::array<QAction *, StandardCpcModels.size()> machine_models{};
    std::array<QAction *, 8> computer_brands{};
    std::array<QAction *, 3> memory_sizes{};
    QAction *mon_ctm_colour = nullptr;
    QAction *mon_green = nullptr;
    QAction *mon_grayscale = nullptr;
    QAction *mon_amber = nullptr;
    QAction *monitor_settings = nullptr;
    QAction *tape_insert = nullptr;
    QAction *tape_eject = nullptr;
    QAction *tape_play = nullptr;
    QAction *tape_stop = nullptr;
    QAction *tape_rewind = nullptr;
    QAction *autotype_start = nullptr;
    QAction *autotype_stop = nullptr;
    QAction *save_screenshot = nullptr;
    QAction *save_raw_screenshot = nullptr;
    QAction *printer_file = nullptr;
    QAction *printer_flush = nullptr;
    QAction *printer_close = nullptr;
    QAction *printer_online = nullptr;
    QAction *toggle_fullscreen = nullptr;
    QAction *hide_menu_bar_in_fullscreen = nullptr;
    QAction *hide_status_bar_in_fullscreen = nullptr;
    QAction *roms = nullptr;
    QAction *map_keyboard = nullptr;
    QAction *configure_joystick = nullptr;
};

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;
    void start_gdb_server(uint16_t port);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    std::unique_ptr<GdbRsp::TcpServer> gdb_server;
    uint64_t last_gdb_session_id = 0;
    Ui::MainWindow *ui;
    CpcInputQueue input_queue;
    CpcFrameExchange frame_exchange;
    CpcDisplayWindow *display_window;
    CpcDisplayRenderer *display_renderer;
    QWidget *display_container;
    EmulationCommandQueue emulation_command_queue;
    EmulationThread *emulation_thread;
    DebuggerWindow *debugger_window;
    ApplicationSettings settings;
    uint16_t gdb_port;
    ModelType selected_model;
    MachineConfiguration active_machine = model_configuration(DefaultCpcModel);
    bool machine_configuration_pending = true;
    CRTC::Type selected_crtc_type;
    bool configuration_restored;
    EmulationUiState emulation_ui_state;
    QDialog *autotype_dialog;
    QPlainTextEdit *autotype_text_edit;
    JoystickConfigurationDialog *joystick_configuration_dialog;
    JoystickSnapshot joystick_snapshot;
    MenuActions actions;
    std::array<bool, 2> archive_disk_inserted{};
    std::array<QLabel *, 2> drive_activity_leds{};
    QLabel *keyboard_layer_status = nullptr;
    QLabel *gdb_status = nullptr;
    QFrame *gdb_status_separator = nullptr;
    QLabel *emulation_speed_status = nullptr;
    QSize normal_window_size;
    bool fullscreen;
    bool fullscreen_fit_to_screen;

    void create_menus();
    void create_status_bar();
    void open_gdb_start_dialog();
    void stop_gdb_server();
    void update_gdb_server_actions();
    void apply_emulation_ui_state(const EmulationUiState& state);
    void apply_runtime_status(const EmulationRuntimeStatus& status);
    void open_disc_dialog(int drive);
    void open_blank_disc_dialog(int drive);
    void open_tape_dialog();
    void open_snapshot_dialog();
    void save_snapshot_dialog(int memory_kb);
    void save_screenshot_dialog(bool raw);
    void open_binary_dialog();
    void open_autotype_dialog();
    void open_rom_settings();
    void open_keyboard_mapping();
    void open_joystick_configuration();
    void open_monitor_settings();
    void open_emulation_speed_settings();
    void save_breakpoints_dialog();
    void load_breakpoints_dialog();
    void apply_debugger_disassembly_settings();
    void open_printer_output_dialog();
    void apply_window_size_constraints();
    void set_fullscreen(bool enabled, bool fit_to_screen);
    void apply_fullscreen_chrome();
    void update_display_geometry();
    void restore_configuration();
    void reset_machine(ModelType model);
    void edit_machine_configuration(MachineConfiguration configuration);
    void update_machine_actions();
    void update_model_actions();
    bool insert_disk_source(int drive, const MediaSource& source);
    bool insert_tape_source(const MediaSource& source);
    std::optional<ArchiveMember> select_archive_member(
        const QString& archive_filename,
        const QStringList& extensions,
        const QString& dialog_title);
    std::optional<ArchiveMember> extract_archive_member(
        const QString& archive_filename,
        const QString& member_filename,
        const QString& dialog_title);
    void show_message_box(const MessageBoxRequest& request);
    void release_all_keys();
    bool trigger_function_shortcut(QKeyEvent *event);
};

#endif // MAINWINDOW_H
