#ifndef DEBUGGERWINDOW_HPP
#define DEBUGGERWINDOW_HPP

#include <QMainWindow>
#include <QTimer>

#include "EmulationCommands.hpp"
#include "EmulationUiState.hpp"
#include "RomSource.hpp"

#include <array>
#include <optional>
#include <QString>

class QCheckBox;
class QCloseEvent;
class QComboBox;
class QDialog;
class QFrame;
class QLabel;
class QLineEdit;
class QMenu;
class QRadioButton;
class QScrollBar;
class QStackedWidget;
class QPushButton;
class DisassemblyModel;
class DisassemblyView;
class DiscDumpModel;
class DiscDumpView;
class HexValueEdit;
class HexdumpModel;
class HexdumpView;
class StackModel;
class StackView;

class DebuggerWindow final : public QMainWindow
{
    Q_OBJECT

public:
    explicit DebuggerWindow(EmulationCommandQueue& command_queue, QWidget *parent = nullptr);

    void apply_emulation_ui_state(const EmulationUiState& state);
    void set_rom_sources(const std::array<RomSource, 17>& sources);
    void jump_to_pc();
    void go_to_address();
    void toggle_breakpoint();
    void clear_all_breakpoints();
    void show_inline_assembler();
    void find_instruction();
    void set_debug_menu(QMenu *menu);

protected:
    void closeEvent(QCloseEvent *event) override;

private:
    enum RegisterIndex {
        RegAF,
        RegHL,
        RegDE,
        RegBC,
        RegIX,
        RegIY,
        RegAFAlt,
        RegHLAlt,
        RegDEAlt,
        RegBCAlt,
        RegSP,
        RegPC,
        RegI,
        RegR,
        RegIM,
        RegisterCount
    };

    EmulationCommandQueue& command_queue;
    CPC::ExecutionMode execution_mode;
    bool gdb_attached = false;
    QTimer remote_continue_hide_timer;

    std::array<HexValueEdit *, RegisterCount> register_values;
    std::array<HexValueEdit *, 18> crtc_register_values;
    std::array<HexValueEdit *, 16> psg_register_values;
    std::array<HexValueEdit *, 4> ppi_register_values;
    std::array<HexValueEdit *, 5> vdu_values;
    std::array<HexValueEdit *, 17> gate_array_palette_values;
    std::array<QFrame *, 17> gate_array_colour_values;
    HexValueEdit *gate_array_mode_value;
    QCheckBox *periphery_lower_rom_disabled;
    QCheckBox *periphery_upper_rom_disabled;
    std::array<QLineEdit *, 4> periphery_memory_pages;
    QCheckBox *tape_motor_on;
    QLineEdit *tape_strobe;
    QLineEdit *tape_current_block;
    QLineEdit *tape_block_length;
    QComboBox *tape_block;
    QCheckBox *fdc_motor_on;
    QLineEdit *fdc_command;
    QLineEdit *fdc_direction;
    QLineEdit *fdc_phase;
    std::array<QLineEdit *, 2> fdc_side;
    std::array<QLineEdit *, 2> fdc_track;
    std::array<QLineEdit *, 2> fdc_sector;
    QComboBox *disc_drive;
    QComboBox *disc_side;
    QComboBox *disc_track;
    QLabel *disc_read_only;
    QLabel *disc_message;
    QStackedWidget *disc_content;
    DiscDumpModel *disc_dump_model;
    DiscDumpView *disc_dump_view;
    QScrollBar *disc_dump_scrollbar;
    DebuggerDiscViewState disc_view_state;
    int disc_dump_total_lines;
    bool updating_disc_view;
    HexValueEdit *flags_value;
    QLineEdit *beam_x_value;
    QLineEdit *beam_y_value;
    QLabel *state_value;
    DisassemblyModel *disassembly_model;
    DisassemblyView *disassembly_view;
    QScrollBar *disassembly_scrollbar;
    StackModel *stack_model;
    StackView *stack_view;
    QScrollBar *stack_scrollbar;
    HexdumpModel *hexdump_model;
    HexdumpView *hexdump_view;
    QScrollBar *hexdump_scrollbar;

    QRadioButton *memory_read_button;
    QRadioButton *memory_write_button;
    QRadioButton *memory_manual_button;
    QCheckBox *lower_rom_checkbox;
    QCheckBox *upper_rom_checkbox;
    QComboBox *expansion_rom_combo;
    std::array<QComboBox *, 4> memory_page_combos;
    DebuggerMemoryViewState memory_view_state;
    bool updating_memory_view;
    QString memory_find_pattern;
    bool memory_find_hex;
    QString memory_binary_directory;

    QDialog *inline_assembler_dialog;
    HexValueEdit *inline_assembler_address;
    QCheckBox *inline_assembler_follow_pc;
    QLineEdit *inline_assembler_opcode;
    QPushButton *inline_assembler_button;
    bool inline_assembler_pending;
    QDialog *find_instruction_dialog;
    HexValueEdit *find_instruction_address;
    QLineEdit *find_instruction_opcode;
    QPushButton *find_instruction_button;
    bool find_instruction_pending;
    QString last_find_instruction;
    word last_pc;
    QMenu *debug_menu;
    std::optional<word> debug_context_address;

    void create_layout();
    QWidget *create_periphery_page(QWidget *parent);
    void send_memory_view_state();
    void send_disc_view_state();
    void update_memory_view(const DebuggerSnapshot& snapshot);
    void update_disc_view(const DebuggerDiscSnapshot& snapshot);
    void navigate_disassembly(DebuggerNavigation navigation, word address = 0);
    word first_disassembly_address() const;
    word debug_action_address() const;
    void update_controls();
    void update_snapshot(const DebuggerSnapshot& snapshot);
    void find_in_memory(word address);
    void goto_memory_address(word address);
    void save_memory_binary(word address);
    void load_memory_binary(word address);
    void show_inline_assembler(word address);
    void find_instruction(word address);
    void handle_instruction_result(const DebuggerInstructionResult& result);
};

#endif // DEBUGGERWINDOW_HPP
