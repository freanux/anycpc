#include "DebuggerWindow.hpp"

#include "DisassemblyModel.hpp"
#include "DisassemblyView.hpp"
#include "DiscDumpModel.hpp"
#include "DiscDumpView.hpp"
#include "HexdumpModel.hpp"
#include "HexdumpView.hpp"
#include "HexInputDialog.hpp"
#include "HexValueEdit.hpp"
#include "StackModel.hpp"
#include "StackView.hpp"

#include <algorithm>
#include <iterator>
#include <optional>
#include <QAbstractSlider>
#include <QCheckBox>
#include <QCloseEvent>
#include <QComboBox>
#include <QColor>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFont>
#include <QFontDatabase>
#include <QFrame>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QLayout>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QRadioButton>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QSizePolicy>
#include <QSplitter>
#include <QStackedWidget>
#include <QStatusBar>
#include <QTabBar>
#include <QTabWidget>
#include <QTimer>
#include <QVBoxLayout>

#include <QApplication>

namespace {

constexpr int DebuggerScrollBarWidth = 18;

void configure_debugger_scrollbar(QScrollBar *scrollbar)
{
    scrollbar->setRange(0, 0xffff);
    scrollbar->setTracking(true);
    scrollbar->setFixedWidth(DebuggerScrollBarWidth);
    scrollbar->setStyleSheet(
        QStringLiteral("QScrollBar::handle:vertical { min-height: 24px; }"));
}

QFont debugger_font()
{
    QFont font =
        QFontDatabase::systemFont(QFontDatabase::FixedFont);

    font.setStyleHint(QFont::Monospace);
    font.setFixedPitch(true);
    return font;
}

QFont debugger_ui_font()
{
    return QApplication::font();
}

QWidget *create_register_field(const QString& name, HexValueEdit *value, QWidget *parent,
                               bool centred = false)
{
    auto *field = new QWidget(parent);
    auto *layout = new QVBoxLayout(field);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    auto *label = new QLabel(name, field);
    label->setStyleSheet(QStringLiteral("color: #0000a0;"));
    if (centred) {
        label->setAlignment(Qt::AlignHCenter | Qt::AlignVCenter);
    } else {
        label->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        const int value_text_width = value->fontMetrics().horizontalAdvance(
            QString(value->maxLength(), QLatin1Char('0')));
        const int value_text_offset = (value->width() - value_text_width) / 2;
        label->setContentsMargins(value_text_offset, 0, 0, 0);
    }
    layout->addWidget(label);
    if (centred) {
        layout->addWidget(value, 0, Qt::AlignHCenter);
    } else {
        layout->addWidget(value);
    }
    field->setMinimumWidth(std::max(label->sizeHint().width(), value->width()));
    return field;
}

QLineEdit *create_status_value(const QString& text, int minimum_characters, QWidget *parent)
{
    auto *value = new QLineEdit(text, parent);
    value->setReadOnly(true);
    value->setFocusPolicy(Qt::NoFocus);
    value->setAlignment(Qt::AlignCenter);
    if (minimum_characters > 0) {
        value->setMinimumWidth(value->fontMetrics().horizontalAdvance(
            QString(minimum_characters, QLatin1Char('M'))) + 12);
        value->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    } else {
        value->setMinimumWidth(0);
        value->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    }
    return value;
}

void configure_status_checkbox(QCheckBox *checkbox)
{
    checkbox->setFocusPolicy(Qt::NoFocus);
    checkbox->setAttribute(Qt::WA_TransparentForMouseEvents);
}

} // namespace

DebuggerWindow::DebuggerWindow(EmulationCommandQueue& command_queue, QWidget *parent)
    : QMainWindow(parent, Qt::Dialog)
    , command_queue(command_queue)
    , execution_mode(CPC::ExecutionMode::Running)
    , gate_array_mode_value(nullptr)
    , periphery_lower_rom_disabled(nullptr)
    , periphery_upper_rom_disabled(nullptr)
    , periphery_memory_pages{{nullptr, nullptr, nullptr, nullptr}}
    , tape_motor_on(nullptr)
    , tape_strobe(nullptr)
    , tape_current_block(nullptr)
    , tape_block_length(nullptr)
    , tape_block(nullptr)
    , fdc_motor_on(nullptr)
    , fdc_command(nullptr)
    , fdc_direction(nullptr)
    , fdc_phase(nullptr)
    , fdc_side{{nullptr, nullptr}}
    , fdc_track{{nullptr, nullptr}}
    , fdc_sector{{nullptr, nullptr}}
    , disc_drive(nullptr)
    , disc_side(nullptr)
    , disc_track(nullptr)
    , disc_read_only(nullptr)
    , disc_message(nullptr)
    , disc_content(nullptr)
    , disc_dump_model(nullptr)
    , disc_dump_view(nullptr)
    , disc_dump_scrollbar(nullptr)
    , disc_view_state()
    , disc_dump_total_lines(0)
    , updating_disc_view(false)
    , flags_value(nullptr)
    , beam_x_value(nullptr)
    , beam_y_value(nullptr)
    , state_value(nullptr)
    , disassembly_model(nullptr)
    , disassembly_view(nullptr)
    , disassembly_scrollbar(nullptr)
    , stack_model(nullptr)
    , stack_view(nullptr)
    , stack_scrollbar(nullptr)
    , hexdump_model(nullptr)
    , hexdump_view(nullptr)
    , hexdump_scrollbar(nullptr)
    , memory_read_button(nullptr)
    , memory_write_button(nullptr)
    , memory_manual_button(nullptr)
    , lower_rom_checkbox(nullptr)
    , upper_rom_checkbox(nullptr)
    , expansion_rom_combo(nullptr)
    , memory_page_combos{{nullptr, nullptr, nullptr, nullptr}}
    , updating_memory_view(false)
    , memory_find_hex(true)
    , inline_assembler_dialog(nullptr)
    , inline_assembler_address(nullptr)
    , inline_assembler_follow_pc(nullptr)
    , inline_assembler_opcode(nullptr)
    , inline_assembler_button(nullptr)
    , inline_assembler_pending(false)
    , find_instruction_dialog(nullptr)
    , find_instruction_address(nullptr)
    , find_instruction_opcode(nullptr)
    , find_instruction_button(nullptr)
    , find_instruction_pending(false)
    , last_pc(0)
    , debug_menu(nullptr)
{
    register_values.fill(nullptr);
    crtc_register_values.fill(nullptr);
    psg_register_values.fill(nullptr);
    ppi_register_values.fill(nullptr);
    vdu_values.fill(nullptr);
    gate_array_palette_values.fill(nullptr);
    gate_array_colour_values.fill(nullptr);
    setWindowTitle(tr("Debugger/Inspector"));
    setAttribute(Qt::WA_QuitOnClose, false);
    setMinimumHeight(724);

    // Give GDB's temporary-breakpoint steps time to reach their stop.
    remote_continue_hide_timer.setSingleShot(true);
    remote_continue_hide_timer.setInterval(150);
    connect(&remote_continue_hide_timer, &QTimer::timeout, this, [this] {
        if (gdb_attached && execution_mode == CPC::ExecutionMode::Running) hide();
    });

    setFont(debugger_font());

    create_layout();
    resize(minimumWidth(), minimumHeight());
    update_controls();
}

void DebuggerWindow::create_layout()
{
    auto *tabs = new QTabWidget(this);
    tabs->setTabPosition(QTabWidget::South);
    if (QTabBar *tab_bar = tabs->findChild<QTabBar *>()) {
        tab_bar->setFont(debugger_ui_font());
    }

    auto *central = new QWidget(tabs);
    auto *main_layout = new QVBoxLayout(central);
    main_layout->setContentsMargins(6, 6, 6, 6);
    main_layout->setSpacing(6);

    auto *top_panel = new QWidget(central);
    top_panel->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    auto *top_layout = new QHBoxLayout(top_panel);
    top_layout->setContentsMargins(0, 0, 0, 0);
    top_layout->setSpacing(4);

    auto *register_panel = new QFrame(top_panel);
    register_panel->setFrameStyle(QFrame::StyledPanel | QFrame::Sunken);
    register_panel->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Expanding);
    auto *register_layout = new QVBoxLayout(register_panel);
    register_layout->setContentsMargins(4, 4, 4, 4);
    register_layout->setSpacing(4);

    auto *primary_registers = new QHBoxLayout;
    primary_registers->setSpacing(3);
    flags_value = new HexValueEdit(8, HexValueEdit::Access::Editable, register_panel);
    primary_registers->addWidget(create_register_field(QStringLiteral("SZ-H-VNC"), flags_value,
                                                       register_panel));

    struct RegisterField {
        const char *name;
        RegisterIndex index;
        int digits;
    };
    const RegisterField primary_fields[] = {
        {"AF", RegAF, 4}, {"HL", RegHL, 4}, {"DE", RegDE, 4},
        {"BC", RegBC, 4}, {"IX", RegIX, 4}, {"IY", RegIY, 4}
    };
    for (const RegisterField& definition : primary_fields) {
        register_values[definition.index] = new HexValueEdit(
            definition.digits, HexValueEdit::Access::Editable, register_panel);
        primary_registers->addWidget(create_register_field(
            QString::fromLatin1(definition.name), register_values[definition.index], register_panel));
    }
    register_layout->addLayout(primary_registers);

    auto *secondary_registers = new QHBoxLayout;
    secondary_registers->setSpacing(3);
    const RegisterField secondary_fields[] = {
        {"I", RegI, 2}, {"R", RegR, 2}, {"IM", RegIM, 1},
        {"AF'", RegAFAlt, 4}, {"HL'", RegHLAlt, 4}, {"DE'", RegDEAlt, 4},
        {"BC'", RegBCAlt, 4}, {"SP", RegSP, 4}, {"PC", RegPC, 4}
    };
    for (const RegisterField& definition : secondary_fields) {
        register_values[definition.index] = new HexValueEdit(
            definition.digits, HexValueEdit::Access::Editable, register_panel);
        secondary_registers->addWidget(create_register_field(
            QString::fromLatin1(definition.name), register_values[definition.index], register_panel,
            definition.index == RegI || definition.index == RegR ||
            definition.index == RegIM));
    }
    register_layout->addLayout(secondary_registers);

    // Z80 interrupt mode is the only register shown in hexadecimal whose valid
    // domain is smaller than the field width.
    register_values[RegIM]->setValidator(new QRegularExpressionValidator(
        QRegularExpression(QStringLiteral("[0-2]")), register_values[RegIM]));

    // The flags field is an eight-bit overwrite field.  All bits are real Z80
    // flag-register bits, including the undocumented bits 5 and 3 represented
    // by '-' in the traditional SZ-H-VNC label.
    flags_value->set_binary_mode();
    connect(flags_value, &HexValueEdit::valueEdited, this,
            [this](unsigned int value) {
        if (execution_mode != CPC::ExecutionMode::Paused) return;
        command_queue.push<CommandParameterDebuggerZ80Register>(
            EmulationCommand::DebuggerSetZ80Register, CpcDebug::Register::F,
            static_cast<word>(value));
    });

    const std::array<CpcDebug::Register, RegisterCount> z80_registers = {{
        CpcDebug::Register::AF, CpcDebug::Register::HL, CpcDebug::Register::DE,
        CpcDebug::Register::BC, CpcDebug::Register::IX, CpcDebug::Register::IY,
        CpcDebug::Register::AFAlt, CpcDebug::Register::HLAlt,
        CpcDebug::Register::DEAlt, CpcDebug::Register::BCAlt,
        CpcDebug::Register::SP, CpcDebug::Register::PC, CpcDebug::Register::I,
        CpcDebug::Register::R, CpcDebug::Register::IM
    }};
    for (size_t index = 0; index < register_values.size(); ++index) {
        HexValueEdit *edit = register_values[index];
        connect(edit, &HexValueEdit::valueEdited, this,
                [this, index, z80_registers](unsigned int value) {
            if (execution_mode != CPC::ExecutionMode::Paused) return;

            command_queue.push<CommandParameterDebuggerZ80Register>(
                EmulationCommand::DebuggerSetZ80Register, z80_registers[index],
                static_cast<word>(value));
        });
    }

    register_panel->setMinimumWidth(register_panel->sizeHint().width());
    top_layout->addWidget(register_panel);

    auto *memory_panel = new QFrame(top_panel);
    memory_panel->setFont(debugger_ui_font());
    memory_panel->setFrameStyle(QFrame::StyledPanel | QFrame::Sunken);
    memory_panel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    auto *memory_layout = new QGridLayout(memory_panel);
    memory_layout->setContentsMargins(5, 4, 5, 4);
    memory_layout->setHorizontalSpacing(5);
    memory_layout->setVerticalSpacing(2);

    memory_read_button = new QRadioButton(tr("read only"), memory_panel);
    memory_write_button = new QRadioButton(tr("write only"), memory_panel);
    memory_manual_button = new QRadioButton(tr("select manually:"), memory_panel);
    memory_read_button->setChecked(true);
    memory_layout->addWidget(memory_read_button, 0, 0);
    memory_layout->addWidget(memory_write_button, 1, 0);
    memory_layout->addWidget(memory_manual_button, 2, 0);

    const char *address_ranges[] = {"0000-3FFF", "4000-7FFF", "8000-BFFF", "C000-FFFF"};
    for (int page = 0; page < 4; ++page) {
        memory_layout->addWidget(new QLabel(QString::fromLatin1(address_ranges[page]), memory_panel),
                                 page, 1);
        memory_page_combos[static_cast<size_t>(page)] = new QComboBox(memory_panel);
        for (int bank = 0; bank < 8; ++bank) {
            for (int block = 0; block < 4; ++block) {
                memory_page_combos[static_cast<size_t>(page)]->addItem(
                    tr("Bnk%1/Blk%2").arg(bank).arg(block));
            }
        }
        memory_page_combos[static_cast<size_t>(page)]->setCurrentIndex(page);
        memory_layout->addWidget(memory_page_combos[static_cast<size_t>(page)], page, 2);
    }

    auto *rom_options = new QWidget(memory_panel);
    auto *rom_options_layout = new QHBoxLayout(rom_options);
    rom_options_layout->setContentsMargins(0, 0, 0, 0);
    rom_options_layout->setSpacing(3);
    upper_rom_checkbox = new QCheckBox(tr("up"), rom_options);
    lower_rom_checkbox = new QCheckBox(tr("lo"), rom_options);
    expansion_rom_combo = new QComboBox(rom_options);
    for (int rom = 0; rom < 16; ++rom) {
        expansion_rom_combo->addItem(
            QStringLiteral("%1-%2").arg(rom, 2, 16, QLatin1Char('0')).toUpper().arg(tr("empty")));
    }
    rom_options_layout->addWidget(upper_rom_checkbox);
    rom_options_layout->addWidget(lower_rom_checkbox);
    rom_options_layout->addWidget(expansion_rom_combo, 1);
    memory_layout->addWidget(rom_options, 3, 0);
    memory_layout->setColumnStretch(0, 1);

    const auto memory_view_changed = [this] { send_memory_view_state(); };
    connect(memory_read_button, &QRadioButton::clicked, this, memory_view_changed);
    connect(memory_write_button, &QRadioButton::clicked, this, memory_view_changed);
    connect(memory_manual_button, &QRadioButton::clicked, this, memory_view_changed);
    connect(upper_rom_checkbox, &QCheckBox::clicked, this, memory_view_changed);
    connect(lower_rom_checkbox, &QCheckBox::clicked, this, memory_view_changed);
    connect(expansion_rom_combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this](int) { send_memory_view_state(); });
    for (QComboBox *combo : memory_page_combos) {
        connect(combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
                [this](int) { send_memory_view_state(); });
    }

    memory_panel->setMinimumWidth(memory_panel->minimumSizeHint().width());
    top_layout->addWidget(memory_panel, 1);

    const int top_panel_minimum_width =
        register_panel->minimumWidth() + memory_panel->minimumWidth() + top_layout->spacing();
    top_panel->setMinimumWidth(top_panel_minimum_width);
    main_layout->addWidget(top_panel);

    auto *content_splitter = new QSplitter(Qt::Vertical, central);
    auto *splitter = new QSplitter(Qt::Horizontal);

    auto *disassembly_panel = new QWidget(splitter);
    auto *disassembly_layout = new QHBoxLayout(disassembly_panel);
    disassembly_layout->setContentsMargins(0, 0, 0, 0);
    disassembly_layout->setSpacing(0);

    disassembly_model = new DisassemblyModel(this);
    disassembly_view = new DisassemblyView(disassembly_panel);
    disassembly_view->setModel(disassembly_model);
    connect(disassembly_view, &DisassemblyView::navigation_requested, this,
            [this](DebuggerNavigation navigation, word address) {
                navigate_disassembly(navigation, address);
            });
    connect(disassembly_view, &DisassemblyView::breakpoint_toggle_requested, this,
            [this](word address) {
                command_queue.push<CommandParameterDebuggerBreakpoint>(
                    EmulationCommand::DebuggerToggleBreakpoint, address);
            });
    connect(disassembly_view, &DisassemblyView::debug_menu_requested, this,
            [this](word address, bool address_valid,
                   const QPoint& global_position) {
                if (!debug_menu) return;
                debug_context_address = address_valid
                    ? address : first_disassembly_address();
                QMenu context_menu(disassembly_view);
                context_menu.setFont(debug_menu->font());
                context_menu.addActions(debug_menu->actions());
                context_menu.exec(global_position);
                debug_context_address.reset();
            });

    disassembly_scrollbar = new QScrollBar(Qt::Vertical, disassembly_panel);
    configure_debugger_scrollbar(disassembly_scrollbar);
    disassembly_scrollbar->setSingleStep(1);
    disassembly_scrollbar->setPageStep(18);

    connect(disassembly_view, &DisassemblyView::visible_line_count_changed, this,
            [this](int line_count) {
                disassembly_scrollbar->setPageStep(line_count);
                command_queue.push<CommandParameterDebuggerLineCount>(
                    EmulationCommand::DebuggerSetDisassemblyLineCount, line_count);
            });
    connect(disassembly_scrollbar, &QScrollBar::actionTriggered, this,
            [this](int action) {
                switch (static_cast<QAbstractSlider::SliderAction>(action)) {
                    case QAbstractSlider::SliderSingleStepSub:
                        navigate_disassembly(DebuggerNavigation::PreviousInstruction);
                        break;
                    case QAbstractSlider::SliderSingleStepAdd:
                        navigate_disassembly(DebuggerNavigation::NextInstruction);
                        break;
                    case QAbstractSlider::SliderPageStepSub:
                        navigate_disassembly(DebuggerNavigation::PreviousPage);
                        break;
                    case QAbstractSlider::SliderPageStepAdd:
                        navigate_disassembly(DebuggerNavigation::NextPage);
                        break;
                    case QAbstractSlider::SliderToMinimum:
                        navigate_disassembly(DebuggerNavigation::GotoAddress, 0);
                        break;
                    case QAbstractSlider::SliderToMaximum:
                        navigate_disassembly(DebuggerNavigation::GotoAddress, 0xffff);
                        break;
                    case QAbstractSlider::SliderMove:
                    case QAbstractSlider::SliderNoAction:
                        break;
                }
            });
    connect(disassembly_scrollbar, &QScrollBar::sliderMoved, this,
            [this](int position) {
                navigate_disassembly(DebuggerNavigation::GotoAddress,
                                     static_cast<word>(position));
            });

    disassembly_layout->addWidget(disassembly_view, 1);
    disassembly_layout->addWidget(disassembly_scrollbar);

    auto *stack_panel = new QWidget(splitter);
    auto *stack_layout = new QHBoxLayout(stack_panel);
    stack_layout->setContentsMargins(0, 0, 0, 0);
    stack_layout->setSpacing(0);

    stack_model = new StackModel(this);
    stack_view = new StackView(stack_panel);
    stack_view->setModel(stack_model);

    stack_scrollbar = new QScrollBar(Qt::Vertical, stack_panel);
    configure_debugger_scrollbar(stack_scrollbar);
    stack_scrollbar->setSingleStep(2);
    stack_scrollbar->setPageStep(36);

    connect(stack_scrollbar, &QScrollBar::valueChanged, this,
            [this](int position) {
                command_queue.push<CommandParameterDebuggerStackAddress>(
                    EmulationCommand::DebuggerSetStackAddress, static_cast<word>(position));
            });
    connect(stack_view, &StackView::scroll_lines_requested, this,
            [this](int lines) {
                const int address = std::max(0, std::min(
                    0xffff, stack_scrollbar->value() + lines * 2));
                stack_scrollbar->setValue(address);
            });
    connect(stack_view, &StackView::visible_line_count_changed, this,
            [this](int line_count) {
                stack_scrollbar->setPageStep(line_count * 2);
                command_queue.push<CommandParameterDebuggerStackLineCount>(
                    EmulationCommand::DebuggerSetStackLineCount, line_count);
            });

    stack_layout->addWidget(stack_view, 1);
    stack_layout->addWidget(stack_scrollbar);

    splitter->addWidget(disassembly_panel);
    splitter->addWidget(stack_panel);
    splitter->setStretchFactor(0, 4);
    splitter->setStretchFactor(1, 1);

    auto *hexdump_panel = new QWidget;
    auto *hexdump_layout = new QHBoxLayout(hexdump_panel);
    hexdump_layout->setContentsMargins(0, 0, 0, 0);
    hexdump_layout->setSpacing(0);

    hexdump_model = new HexdumpModel(this);
    hexdump_view = new HexdumpView(hexdump_panel);
    hexdump_view->setModel(hexdump_model);
    connect(hexdump_view, &ByteDumpView::byte_edited, this,
            [this](unsigned int address, byte value) {
        if (execution_mode != CPC::ExecutionMode::Paused || address > 0xffff) return;
        command_queue.push<CommandParameterDebuggerMemoryByte>(
            EmulationCommand::DebuggerWriteMemoryByte,
            static_cast<word>(address), value);
    });
    connect(hexdump_view, &ByteDumpView::reveal_edit_address_requested, this,
            [this](unsigned int address) {
        hexdump_scrollbar->setValue(static_cast<int>(address & 0xfff0));
    });

    hexdump_scrollbar = new QScrollBar(Qt::Vertical, hexdump_panel);
    configure_debugger_scrollbar(hexdump_scrollbar);
    hexdump_scrollbar->setMaximum(0xfff0);
    hexdump_scrollbar->setSingleStep(16);
    hexdump_scrollbar->setPageStep(128);

    connect(hexdump_scrollbar, &QScrollBar::valueChanged, this,
            [this](int position) {
                command_queue.push<CommandParameterDebuggerHexdumpAddress>(
                    EmulationCommand::DebuggerSetHexdumpAddress,
                    static_cast<word>(position & 0xfff0));
            });
    connect(hexdump_view, &HexdumpView::scroll_lines_requested, this,
            [this](int lines) {
                const int address = std::max(0, std::min(
                    0xfff0, hexdump_scrollbar->value() + lines * 16));
                hexdump_scrollbar->setValue(address);
            });
    connect(hexdump_view, &HexdumpView::visible_line_count_changed, this,
            [this](int line_count) {
                hexdump_scrollbar->setPageStep(line_count * 16);
                command_queue.push<CommandParameterDebuggerHexdumpLineCount>(
                    EmulationCommand::DebuggerSetHexdumpLineCount, line_count);
            });
    connect(hexdump_view, &HexdumpView::find_memory_requested,
            this, &DebuggerWindow::find_in_memory);
    connect(hexdump_view, &HexdumpView::goto_address_requested,
            this, &DebuggerWindow::goto_memory_address);
    connect(hexdump_view, &HexdumpView::save_memory_requested,
            this, &DebuggerWindow::save_memory_binary);
    connect(hexdump_view, &HexdumpView::load_memory_requested,
            this, &DebuggerWindow::load_memory_binary);

    hexdump_layout->addWidget(hexdump_view, 1);
    hexdump_layout->addWidget(hexdump_scrollbar);

    content_splitter->addWidget(splitter);
    content_splitter->addWidget(hexdump_panel);
    content_splitter->setStretchFactor(0, 3);
    content_splitter->setStretchFactor(1, 1);
    main_layout->addWidget(content_splitter, 1);

    auto *periphery = create_periphery_page(tabs);
    tabs->addTab(central, tr("CPU/Memory"));
    tabs->addTab(periphery, tr("Periphery"));
    setCentralWidget(tabs);

    const QMargins main_margins = main_layout->contentsMargins();
    const int central_minimum_width = top_panel_minimum_width
        + main_margins.left() + main_margins.right();
    central->setMinimumWidth(central_minimum_width);
    tabs->setMinimumWidth(central_minimum_width);
    // The CPU register/memory row is the real hard horizontal constraint.
    // QTabWidget::minimumSizeHint() also includes the wide periphery forms and
    // made their comfortable size an unnecessarily rigid window minimum.
    setMinimumWidth(std::max(minimumWidth(), central_minimum_width));

    state_value = new QLabel(tr("Running"), this);
    state_value->setContentsMargins(0, 0, 6, 0);
    statusBar()->addPermanentWidget(state_value);
    setMinimumHeight(std::max(minimumHeight(), minimumSizeHint().height()));
}

QWidget *DebuggerWindow::create_periphery_page(QWidget *parent)
{
    constexpr int FrameTopMargin = 8;
    constexpr int RegisterGroupGap = 8;

    auto *page = new QWidget(parent);
    auto *page_layout = new QVBoxLayout(page);
    page_layout->setContentsMargins(6, 6, 6, 6);
    page_layout->setSpacing(6);

    auto *register_panel = new QFrame(page);
    register_panel->setFrameStyle(QFrame::StyledPanel | QFrame::Sunken);
    register_panel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

    auto *register_layout = new QVBoxLayout(register_panel);
    register_layout->setContentsMargins(6, FrameTopMargin, 6, 5);
    register_layout->setSpacing(RegisterGroupGap);

    auto *crtc_psg_layout = new QGridLayout;
    crtc_psg_layout->setContentsMargins(0, 0, 0, 0);
    crtc_psg_layout->setHorizontalSpacing(2);
    crtc_psg_layout->setVerticalSpacing(1);

    auto *title = new QLabel(tr("CRTC HD6845:"), register_panel);
    title->setFont(debugger_ui_font());
    title->setStyleSheet(QStringLiteral("color: #0000a0;"));
    title->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    crtc_psg_layout->addWidget(title, 1, 0);

    for (size_t index = 0; index < crtc_register_values.size(); ++index) {
        auto *number = new QLabel(
            QStringLiteral("%1")
                .arg(static_cast<qulonglong>(index), 2, 16, QLatin1Char('0'))
                .toUpper(),
            register_panel);
        number->setStyleSheet(QStringLiteral("color: #0000a0;"));
        number->setAlignment(Qt::AlignHCenter | Qt::AlignVCenter);
        crtc_psg_layout->addWidget(number, 0, static_cast<int>(index) + 1,
                                   Qt::AlignHCenter);

        auto *value = new HexValueEdit(
            2, HexValueEdit::Access::Editable, register_panel);
        crtc_register_values[index] = value;
        connect(value, &HexValueEdit::valueEdited, this,
                [this, index](unsigned int edited_value) {
            if (execution_mode != CPC::ExecutionMode::Paused) return;
            command_queue.push<CommandParameterDebuggerPeripheralRegister>(
                EmulationCommand::DebuggerSetCRTCRegister,
                static_cast<byte>(index), static_cast<byte>(edited_value));
        });
        crtc_psg_layout->addWidget(value, 1, static_cast<int>(index) + 1,
                                   Qt::AlignHCenter);
        crtc_psg_layout->setColumnStretch(static_cast<int>(index) + 1, 1);
    }

    auto *psg_title = new QLabel(tr("PSG AY-3-8912:"), register_panel);
    psg_title->setFont(debugger_ui_font());
    psg_title->setStyleSheet(QStringLiteral("color: #0000a0;"));
    psg_title->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    psg_title->setContentsMargins(0, 0, 3, 0);
    crtc_psg_layout->setRowMinimumHeight(2, RegisterGroupGap);
    crtc_psg_layout->addWidget(psg_title, 3, 0);
    for (size_t index = 0; index < psg_register_values.size(); ++index) {
        auto *value = new HexValueEdit(
            2, HexValueEdit::Access::Editable, register_panel);
        psg_register_values[index] = value;
        connect(value, &HexValueEdit::valueEdited, this,
                [this, index](unsigned int edited_value) {
            if (execution_mode != CPC::ExecutionMode::Paused) return;
            command_queue.push<CommandParameterDebuggerPeripheralRegister>(
                EmulationCommand::DebuggerSetPSGRegister,
                static_cast<byte>(index), static_cast<byte>(edited_value));
        });
        crtc_psg_layout->addWidget(value, 3, static_cast<int>(index) + 1,
                                   Qt::AlignHCenter);
    }

    crtc_psg_layout->setRowMinimumHeight(4, RegisterGroupGap);
    auto *ppi_title = new QLabel(tr("PPI 8255:"), register_panel);
    ppi_title->setFont(debugger_ui_font());
    ppi_title->setStyleSheet(QStringLiteral("color: #0000a0;"));
    ppi_title->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    crtc_psg_layout->addWidget(ppi_title, 5, 0);

    const char *ppi_tooltips[] = {
        "Port A",
        "Port B",
        "Port C",
        "Control byte / Port C bit set/reset"
    };
    const char *ppi_names[] = {"A", "B", "C", "cb"};
    for (size_t index = 0; index < ppi_register_values.size(); ++index) {
        auto *name = new QLabel(
            QString::fromLatin1(ppi_names[index]), register_panel);
        name->setStyleSheet(QStringLiteral("color: #0000a0;"));
        name->setAlignment(Qt::AlignHCenter | Qt::AlignVCenter);
        crtc_psg_layout->addWidget(
            name, 4, static_cast<int>(index) + 1, Qt::AlignHCenter);

        auto *value = new HexValueEdit(
            2, HexValueEdit::Access::Editable, register_panel);
        value->setToolTip(tr(ppi_tooltips[index]));
        ppi_register_values[index] = value;
        connect(value, &HexValueEdit::valueEdited, this,
                [this, index](unsigned int edited_value) {
            if (execution_mode != CPC::ExecutionMode::Paused) return;
            command_queue.push<CommandParameterDebuggerPeripheralRegister>(
                EmulationCommand::DebuggerSetPPIRegister,
                static_cast<byte>(index), static_cast<byte>(edited_value));
        });
        crtc_psg_layout->addWidget(
            value, 5, static_cast<int>(index) + 1, Qt::AlignHCenter);
    }

    register_layout->addLayout(crtc_psg_layout);
    register_panel->setMinimumHeight(register_panel->sizeHint().height());
    page_layout->addWidget(register_panel);

    auto *video_panel = new QFrame(page);
    video_panel->setFrameStyle(QFrame::StyledPanel | QFrame::Sunken);
    video_panel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

    auto *video_layout = new QGridLayout(video_panel);
    video_layout->setContentsMargins(6, FrameTopMargin, 6, 5);
    video_layout->setHorizontalSpacing(2);
    video_layout->setVerticalSpacing(1);
    video_layout->setColumnMinimumWidth(0, std::max({
        title->sizeHint().width(),
        psg_title->sizeHint().width(),
        ppi_title->sizeHint().width()
    }));
    for (int column = 1; column <= 18; ++column) {
        video_layout->setColumnStretch(column, 1);
    }

    const char *vdu_names[] = {"CC", "SL", "VMA", "HS", "VS"};
    const int vdu_digits[] = {2, 3, 4, 2, 2};
    auto *vdu_title = new QLabel(tr("VDU:"), video_panel);
    vdu_title->setFont(debugger_ui_font());
    vdu_title->setStyleSheet(QStringLiteral("color: #0000a0;"));
    vdu_title->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    video_layout->addWidget(vdu_title, 1, 0);
    for (size_t index = 0; index < vdu_values.size(); ++index) {
        const int column = static_cast<int>(index) + 1;
        auto *name = new QLabel(QString::fromLatin1(vdu_names[index]), video_panel);
        name->setStyleSheet(QStringLiteral("color: #0000a0;"));
        name->setAlignment(Qt::AlignHCenter | Qt::AlignVCenter);
        video_layout->addWidget(name, 0, column, Qt::AlignHCenter);

        auto *value = new HexValueEdit(vdu_digits[index], video_panel);
        vdu_values[index] = value;
        video_layout->addWidget(value, 1, column, Qt::AlignHCenter);
    }

    auto *beam_title = new QLabel(tr("Beam:"), video_panel);
    beam_title->setFont(debugger_ui_font());
    beam_title->setStyleSheet(QStringLiteral("color: #0000a0;"));
    beam_title->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    video_layout->addWidget(beam_title, 1, 14, 1, 3);

    const char *beam_names[] = {"X", "Y"};
    QLineEdit **beam_values[] = {&beam_x_value, &beam_y_value};
    for (size_t index = 0; index < std::size(beam_values); ++index) {
        const int column = static_cast<int>(index) + 17;
        auto *name = new QLabel(QString::fromLatin1(beam_names[index]), video_panel);
        name->setStyleSheet(QStringLiteral("color: #0000a0;"));
        name->setAlignment(Qt::AlignHCenter | Qt::AlignVCenter);
        video_layout->addWidget(name, 0, column, Qt::AlignHCenter);

        *beam_values[index] = create_status_value(QStringLiteral("0"), 4,
                                                   video_panel);
        (*beam_values[index])->setFixedWidth((*beam_values[index])->minimumWidth());
        video_layout->addWidget(*beam_values[index], 1, column,
                                Qt::AlignHCenter);
    }

    video_panel->setMinimumHeight(video_panel->sizeHint().height());
    page_layout->addWidget(video_panel);

    auto *gate_array_panel = new QFrame(page);
    gate_array_panel->setFrameStyle(QFrame::StyledPanel | QFrame::Sunken);
    gate_array_panel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    auto *gate_array_layout = new QGridLayout(gate_array_panel);
    gate_array_layout->setContentsMargins(6, FrameTopMargin, 6, 5);
    gate_array_layout->setHorizontalSpacing(2);
    gate_array_layout->setVerticalSpacing(1);

    auto *palette_title = new QLabel(tr("Gate array palette:"), gate_array_panel);
    palette_title->setFont(debugger_ui_font());
    palette_title->setStyleSheet(QStringLiteral("color: #0000a0;"));
    palette_title->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    gate_array_layout->addWidget(palette_title, 1, 0);

    for (size_t index = 0; index < gate_array_palette_values.size(); ++index) {
        const QString name = index == 16
            ? QStringLiteral("bo")
            : QStringLiteral("%1")
                .arg(static_cast<qulonglong>(index), 2, 16, QLatin1Char('0'))
                .toUpper();
        auto *number = new QLabel(name, gate_array_panel);
        number->setStyleSheet(QStringLiteral("color: #0000a0;"));
        number->setAlignment(Qt::AlignHCenter | Qt::AlignVCenter);
        gate_array_layout->addWidget(number, 0, static_cast<int>(index) + 1,
                                     Qt::AlignHCenter);

        auto *value = new HexValueEdit(
            2, HexValueEdit::Access::Editable, gate_array_panel);
        value->setValidator(new QRegularExpressionValidator(
            QRegularExpression(QStringLiteral("(?:0[0-9A-Fa-f]|1[0-9A-Fa-f])")), value));
        gate_array_palette_values[index] = value;
        connect(value, &HexValueEdit::valueEdited, this,
                [this, index](unsigned int edited_value) {
            if (execution_mode != CPC::ExecutionMode::Paused) return;
            command_queue.push<CommandParameterDebuggerGateArrayPalette>(
                EmulationCommand::DebuggerSetGateArrayPalette,
                static_cast<byte>(index), static_cast<byte>(edited_value));
        });
        gate_array_layout->addWidget(value, 1, static_cast<int>(index) + 1,
                                     Qt::AlignHCenter);

        auto *colour = new QFrame(gate_array_panel);
        colour->setFrameStyle(QFrame::Box | QFrame::Plain);
        colour->setLineWidth(1);
        colour->setAutoFillBackground(true);
        colour->setFixedSize(value->width(), value->height());
        gate_array_colour_values[index] = colour;
        gate_array_layout->addWidget(colour, 3, static_cast<int>(index) + 1,
                                     Qt::AlignHCenter);
        gate_array_layout->setColumnStretch(static_cast<int>(index) + 1, 1);
    }

    auto *mode_panel = new QWidget(gate_array_panel);
    auto *mode_layout = new QHBoxLayout(mode_panel);
    mode_layout->setContentsMargins(0, 0, 0, 0);
    mode_layout->setSpacing(3);
    auto *mode_title = new QLabel(tr("Mode:"), mode_panel);
    mode_title->setFont(debugger_ui_font());
    mode_title->setStyleSheet(QStringLiteral("color: #0000a0;"));
    gate_array_mode_value = new HexValueEdit(
        1, HexValueEdit::Access::Editable, mode_panel);
    gate_array_mode_value->setValidator(new QRegularExpressionValidator(
        QRegularExpression(QStringLiteral("[0-3]")), gate_array_mode_value));
    connect(gate_array_mode_value, &HexValueEdit::valueEdited, this,
            [this](unsigned int edited_value) {
        if (execution_mode != CPC::ExecutionMode::Paused) return;
        command_queue.push<CommandParameterDebuggerGateArrayMode>(
            EmulationCommand::DebuggerSetGateArrayMode,
            static_cast<byte>(edited_value));
    });
    mode_layout->addStretch(1);
    mode_layout->addWidget(mode_title);
    mode_layout->addWidget(gate_array_mode_value);
    gate_array_layout->setRowMinimumHeight(2, FrameTopMargin);
    gate_array_layout->addWidget(mode_panel, 3, 0);

    page_layout->addWidget(gate_array_panel);

    auto *rom_panel = new QFrame(page);
    rom_panel->setFont(debugger_ui_font());
    rom_panel->setFrameStyle(QFrame::StyledPanel | QFrame::Sunken);
    rom_panel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    auto *rom_layout = new QGridLayout(rom_panel);
    rom_layout->setContentsMargins(8, FrameTopMargin, 8, 6);
    rom_layout->setHorizontalSpacing(6);
    rom_layout->setVerticalSpacing(3);

    periphery_lower_rom_disabled = new QCheckBox(
        tr("Lower ROM disabled (0000-3FFF)"), rom_panel);
    periphery_upper_rom_disabled = new QCheckBox(
        tr("Upper ROM disabled (C000-FFFF)"), rom_panel);
    configure_status_checkbox(periphery_lower_rom_disabled);
    configure_status_checkbox(periphery_upper_rom_disabled);
    connect(periphery_lower_rom_disabled, &QCheckBox::clicked, this,
            [this](bool disabled) {
        if (execution_mode != CPC::ExecutionMode::Paused) return;
        command_queue.push<CommandParameterDebuggerRomDisabled>(
            EmulationCommand::DebuggerSetRomDisabled,
            DebuggerRom::Lower, disabled);
    });
    connect(periphery_upper_rom_disabled, &QCheckBox::clicked, this,
            [this](bool disabled) {
        if (execution_mode != CPC::ExecutionMode::Paused) return;
        command_queue.push<CommandParameterDebuggerRomDisabled>(
            EmulationCommand::DebuggerSetRomDisabled,
            DebuggerRom::Upper, disabled);
    });
    rom_layout->addWidget(periphery_lower_rom_disabled, 0, 0, 1, 2);
    rom_layout->addWidget(periphery_upper_rom_disabled, 1, 0, 1, 2);

    const char *rom_ranges[] = {
        "0000-3FFF", "4000-7FFF", "8000-BFFF", "C000-FFFF"
    };
    for (size_t index = 0; index < periphery_memory_pages.size(); ++index) {
        const int row = static_cast<int>(index & 1);
        const int column = 2 + static_cast<int>(index / 2) * 2;
        auto *range = new QLabel(QString::fromLatin1(rom_ranges[index]), rom_panel);
        range->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        periphery_memory_pages[index] = create_status_value(
            QStringLiteral("Bank 0 / Block 0"), 0, rom_panel);
        rom_layout->addWidget(range, row, column);
        rom_layout->addWidget(periphery_memory_pages[index], row, column + 1);
        rom_layout->setColumnStretch(column + 1, 1);
    }
    page_layout->addWidget(rom_panel);

    auto *tape_panel = new QFrame(page);
    tape_panel->setFont(debugger_ui_font());
    tape_panel->setFrameStyle(QFrame::StyledPanel | QFrame::Sunken);
    tape_panel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    auto *tape_layout = new QGridLayout(tape_panel);
    tape_layout->setContentsMargins(8, FrameTopMargin, 8, 6);
    tape_layout->setHorizontalSpacing(6);
    tape_layout->setVerticalSpacing(3);

    tape_motor_on = new QCheckBox(tr("Cassette deck motor on"), tape_panel);
    configure_status_checkbox(tape_motor_on);
    connect(tape_motor_on, &QCheckBox::clicked, this, [this](bool on) {
        if (execution_mode != CPC::ExecutionMode::Paused) return;
        command_queue.push<CommandParameterDebuggerTapeMotor>(
            EmulationCommand::DebuggerSetTapeMotor, on);
    });
    tape_layout->addWidget(tape_motor_on, 0, 0, 2, 1, Qt::AlignVCenter);

    auto *strobe_title = new QLabel(tr("Strobe"), tape_panel);
    auto *block_number_title = new QLabel(tr("Block-No."), tape_panel);
    auto *block_length_title = new QLabel(tr("Block length"), tape_panel);
    auto *cassette_block_title = new QLabel(tr("Cas block"), tape_panel);
    strobe_title->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    block_number_title->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    block_length_title->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    cassette_block_title->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    tape_strobe = create_status_value(QStringLiteral("Low"), 5, tape_panel);
    tape_current_block = create_status_value(QStringLiteral("0"), 5, tape_panel);
    tape_block_length = create_status_value(QStringLiteral("0"), 7, tape_panel);
    tape_block = new QComboBox(tape_panel);
    tape_block->addItem(tr("[no tape]"));
    tape_block->setFocusPolicy(Qt::NoFocus);
    tape_block->setAttribute(Qt::WA_TransparentForMouseEvents);
    tape_block->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    connect(tape_block, QOverload<int>::of(&QComboBox::activated), this,
            [this](int block) {
        if (execution_mode != CPC::ExecutionMode::Paused || block < 0) return;
        command_queue.push<CommandParameterDebuggerTapeBlock>(
            EmulationCommand::DebuggerSetTapeBlock, block);
    });

    tape_layout->addWidget(strobe_title, 0, 1);
    tape_layout->addWidget(tape_strobe, 0, 2);
    tape_layout->addWidget(block_number_title, 0, 3);
    tape_layout->addWidget(tape_current_block, 0, 4);
    tape_layout->addWidget(block_length_title, 0, 5);
    tape_layout->addWidget(tape_block_length, 0, 6);
    tape_layout->addWidget(cassette_block_title, 1, 1);
    tape_layout->addWidget(tape_block, 1, 2, 1, 5);
    tape_layout->setColumnStretch(2, 1);
    tape_layout->setColumnStretch(4, 1);
    tape_layout->setColumnStretch(6, 1);
    page_layout->addWidget(tape_panel);

    auto *fdc_panel = new QFrame(page);
    fdc_panel->setFont(debugger_ui_font());
    fdc_panel->setFrameStyle(QFrame::StyledPanel | QFrame::Sunken);
    fdc_panel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    auto *fdc_layout = new QGridLayout(fdc_panel);
    fdc_layout->setContentsMargins(8, FrameTopMargin, 8, 6);
    fdc_layout->setHorizontalSpacing(6);
    fdc_layout->setVerticalSpacing(3);

    fdc_motor_on = new QCheckBox(tr("FDC motor on"), fdc_panel);
    configure_status_checkbox(fdc_motor_on);
    connect(fdc_motor_on, &QCheckBox::clicked, this, [this](bool on) {
        if (execution_mode != CPC::ExecutionMode::Paused) return;
        command_queue.push<CommandParameterDebuggerFDCMotor>(
            EmulationCommand::DebuggerSetFDCMotor, on);
    });
    fdc_layout->addWidget(fdc_motor_on, 0, 0, 3, 1, Qt::AlignVCenter);

    const char *fdc_state_names[] = {"Command", "Direction", "Phase"};
    QLineEdit **fdc_state_values[] = {&fdc_command, &fdc_direction, &fdc_phase};
    for (int row = 0; row < 3; ++row) {
        auto *name = new QLabel(tr(fdc_state_names[row]), fdc_panel);
        name->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        *fdc_state_values[row] = create_status_value(QStringLiteral("—"), 18, fdc_panel);
        fdc_layout->addWidget(name, row, 1);
        fdc_layout->addWidget(*fdc_state_values[row], row, 2);
    }

    const char *drive_value_names[] = {"Side", "Track", "Sector"};
    std::array<QLineEdit *, 2> *drive_values[] = {&fdc_side, &fdc_track, &fdc_sector};
    for (int row = 0; row < 3; ++row) {
        for (int drive = 0; drive < 2; ++drive) {
            auto *name = new QLabel(
                tr("%1 %2:").arg(QString::fromLatin1(drive_value_names[row]),
                                  drive == 0 ? QStringLiteral("A") : QStringLiteral("B")),
                fdc_panel);
            name->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
            (*drive_values[row])[drive] = create_status_value(QStringLiteral("0"), 5, fdc_panel);
            const int column = 3 + drive * 2;
            fdc_layout->addWidget(name, row, column);
            fdc_layout->addWidget((*drive_values[row])[drive], row, column + 1);
            fdc_layout->setColumnStretch(column + 1, 1);
        }
    }
    fdc_layout->setColumnStretch(2, 2);
    page_layout->addWidget(fdc_panel);

    auto *disc_panel = new QFrame(page);
    disc_panel->setFont(debugger_ui_font());
    disc_panel->setFrameStyle(QFrame::StyledPanel | QFrame::Sunken);
    disc_panel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    auto *disc_layout = new QVBoxLayout(disc_panel);
    disc_layout->setContentsMargins(0, 0, 0, 0);
    disc_layout->setSpacing(0);

    auto *disc_selection = new QWidget(disc_panel);
    disc_selection->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    auto *disc_selection_layout = new QHBoxLayout(disc_selection);
    disc_selection_layout->setContentsMargins(8, 5, 8, 5);
    disc_selection_layout->setSpacing(6);
    disc_selection_layout->addWidget(new QLabel(tr("Disc dump:"), disc_selection));
    disc_selection_layout->addStretch(1);

    disc_drive = new QComboBox(disc_selection);
    disc_drive->addItem(tr("Drive A:"));
    disc_drive->addItem(tr("Drive B:"));
    disc_side = new QComboBox(disc_selection);
    disc_track = new QComboBox(disc_selection);
    disc_selection_layout->addWidget(new QLabel(tr("Drive"), disc_selection));
    disc_selection_layout->addWidget(disc_drive);
    disc_selection_layout->addWidget(new QLabel(tr("Side"), disc_selection));
    disc_selection_layout->addWidget(disc_side);
    disc_selection_layout->addWidget(new QLabel(tr("Track"), disc_selection));
    disc_selection_layout->addWidget(disc_track);
    disc_selection_layout->addStretch(1);
    disc_read_only = new QLabel(tr("R/O"), disc_selection);
    QFont read_only_font = disc_read_only->font();
    read_only_font.setBold(true);
    disc_read_only->setFont(read_only_font);
    disc_read_only->setStyleSheet(QStringLiteral("color: #0000a0;"));
    disc_selection_layout->addWidget(disc_read_only);
    disc_layout->addWidget(disc_selection);

    disc_content = new QStackedWidget(disc_panel);
    disc_message = new QLabel(tr("No disc image."), disc_content);
    disc_message->setAlignment(Qt::AlignCenter);
    disc_content->addWidget(disc_message);

    auto *disc_dump_panel = new QWidget(disc_content);
    disc_dump_panel->setFont(debugger_font());
    auto *disc_dump_layout = new QHBoxLayout(disc_dump_panel);
    disc_dump_layout->setContentsMargins(0, 0, 0, 0);
    disc_dump_layout->setSpacing(0);
    disc_dump_model = new DiscDumpModel(this);
    disc_dump_view = new DiscDumpView(disc_dump_panel);
    disc_dump_view->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Ignored);
    disc_dump_view->setModel(disc_dump_model);
    disc_content->setMinimumHeight(
        disc_dump_view->verticalHeader()->defaultSectionSize() * 2);
    connect(disc_dump_view, &ByteDumpView::byte_edited, this,
            [this](unsigned int address, byte value) {
        if (execution_mode != CPC::ExecutionMode::Paused) return;
        command_queue.push<CommandParameterDebuggerDiscByte>(
            EmulationCommand::DebuggerWriteDiscByte,
            disc_view_state.drive, disc_view_state.side,
            disc_view_state.track, static_cast<size_t>(address), value);
    });
    connect(disc_dump_view, &ByteDumpView::reveal_edit_address_requested, this,
            [this](unsigned int address) {
        disc_dump_scrollbar->setValue(static_cast<int>(address / 16));
    });
    disc_dump_scrollbar = new QScrollBar(Qt::Vertical, disc_dump_panel);
    disc_dump_scrollbar->setRange(0, 0);
    disc_dump_scrollbar->setTracking(true);
    disc_dump_scrollbar->setFixedWidth(DebuggerScrollBarWidth);
    disc_dump_scrollbar->setStyleSheet(
        QStringLiteral("QScrollBar::handle:vertical { min-height: 24px; }"));
    disc_dump_layout->addWidget(disc_dump_view, 1);
    disc_dump_layout->addWidget(disc_dump_scrollbar);
    disc_content->addWidget(disc_dump_panel);
    disc_layout->addWidget(disc_content, 1);
    page_layout->addWidget(disc_panel, 1);

    connect(disc_drive, qOverload<int>(&QComboBox::currentIndexChanged), this,
            [this](int drive) {
                if (updating_disc_view || drive < 0) return;
                disc_view_state.drive = drive;
                disc_view_state.side = 0;
                disc_view_state.track = 0;
                disc_view_state.first_line = 0;
                send_disc_view_state();
            });
    connect(disc_side, qOverload<int>(&QComboBox::currentIndexChanged), this,
            [this](int side) {
                if (updating_disc_view || side < 0) return;
                disc_view_state.side = side;
                disc_view_state.track = 0;
                disc_view_state.first_line = 0;
                send_disc_view_state();
            });
    connect(disc_track, qOverload<int>(&QComboBox::currentIndexChanged), this,
            [this](int track) {
                if (updating_disc_view || track < 0) return;
                disc_view_state.track = track;
                disc_view_state.first_line = 0;
                send_disc_view_state();
            });
    connect(disc_dump_scrollbar, &QScrollBar::valueChanged, this,
            [this](int first_line) {
                if (updating_disc_view) return;
                disc_view_state.first_line = first_line;
                send_disc_view_state();
            });
    connect(disc_dump_view, &DiscDumpView::scroll_lines_requested, this,
            [this](int lines) {
                disc_dump_scrollbar->setValue(disc_dump_scrollbar->value() + lines);
            });
    connect(disc_dump_view, &DiscDumpView::visible_line_count_changed, this,
            [this](int line_count) {
                const bool keep_bottom_visible =
                    disc_dump_total_lines > 0 &&
                    disc_dump_scrollbar->value() == disc_dump_scrollbar->maximum();
                const auto apply_line_count = [this, line_count, keep_bottom_visible] {
                    int first_line = disc_view_state.first_line;
                    if (keep_bottom_visible) {
                        first_line = std::max(0, disc_dump_total_lines -
                            disc_dump_view->fully_visible_line_count());
                    }
                    if (disc_view_state.line_count == line_count &&
                        disc_view_state.first_line == first_line) return;
                    disc_view_state.line_count = line_count;
                    disc_view_state.first_line = first_line;
                    send_disc_view_state();
                };
                if (updating_disc_view) {
                    QTimer::singleShot(0, this, apply_line_count);
                    return;
                }
                apply_line_count();
            });

    page->setMinimumHeight(page_layout->minimumSize().height());
    return page;
}

void DebuggerWindow::navigate_disassembly(DebuggerNavigation navigation, word address)
{
    command_queue.push<CommandParameterDebuggerNavigate>(
        EmulationCommand::DebuggerNavigate, navigation, address);
}

word DebuggerWindow::first_disassembly_address() const
{
    return disassembly_model && disassembly_model->rowCount() > 0
        ? disassembly_model->address_at(0)
        : 0;
}

word DebuggerWindow::debug_action_address() const
{
    return debug_context_address.value_or(first_disassembly_address());
}

void DebuggerWindow::jump_to_pc()
{
    navigate_disassembly(DebuggerNavigation::FollowPC);
}

void DebuggerWindow::go_to_address()
{
    const auto address = ask_hex_value(
        this, tr("Go to address"), tr("Hex address:"), debug_action_address());
    if (address) {
        navigate_disassembly(DebuggerNavigation::GotoAddress, *address);
    }
}

void DebuggerWindow::set_debug_menu(QMenu *menu)
{
    debug_menu = menu;
}

void DebuggerWindow::show_inline_assembler()
{
    show_inline_assembler(debug_action_address());
}

void DebuggerWindow::show_inline_assembler(word initial_address)
{
    if (!inline_assembler_dialog) {
        inline_assembler_dialog = new QDialog(this, Qt::Tool);
        inline_assembler_dialog->setWindowTitle(tr("Inline assembler"));
        inline_assembler_dialog->setWindowModality(Qt::NonModal);
        inline_assembler_dialog->setAttribute(Qt::WA_QuitOnClose, false);
        inline_assembler_dialog->setFont(debugger_ui_font());

        auto *layout = new QGridLayout(inline_assembler_dialog);
        layout->setSizeConstraint(QLayout::SetFixedSize);
        layout->addWidget(new QLabel(tr("Address:"), inline_assembler_dialog),
                          0, 0);
        inline_assembler_address = new HexValueEdit(
            4, HexValueEdit::Access::Editable, inline_assembler_dialog);
        layout->addWidget(inline_assembler_address, 0, 1);
        inline_assembler_follow_pc = new QCheckBox(
            tr("Follow PC"), inline_assembler_dialog);
        inline_assembler_follow_pc->setChecked(true);
        layout->addWidget(inline_assembler_follow_pc, 0, 2);

        layout->addWidget(new QLabel(tr("Op code:"), inline_assembler_dialog),
                          1, 0);
        inline_assembler_opcode = new QLineEdit(inline_assembler_dialog);
        inline_assembler_opcode->setMinimumWidth(
            inline_assembler_opcode->fontMetrics().horizontalAdvance(
                QString(28, QLatin1Char('M'))));
        layout->addWidget(inline_assembler_opcode, 1, 1, 1, 2);

        auto *buttons = new QDialogButtonBox(inline_assembler_dialog);
        inline_assembler_button = buttons->addButton(
            tr("&Assemble"), QDialogButtonBox::ActionRole);
        QPushButton *close_button = buttons->addButton(
            tr("E&xit"), QDialogButtonBox::RejectRole);
        layout->addWidget(buttons, 2, 0, 1, 3);

        connect(inline_assembler_follow_pc, &QCheckBox::toggled,
                inline_assembler_dialog, [this](bool enabled) {
            if (enabled && !inline_assembler_pending) {
                inline_assembler_address->set_hex_value(last_pc);
            }
        });
        const auto assemble = [this] {
            bool valid = false;
            const word address = static_cast<word>(
                inline_assembler_address->hex_value(&valid));
            const QString instruction =
                inline_assembler_opcode->text().trimmed();
            if (!valid || instruction.isEmpty() || inline_assembler_pending) {
                return;
            }
            inline_assembler_pending = true;
            inline_assembler_button->setEnabled(false);
            command_queue.push<CommandParameterDebuggerInstruction>(
                EmulationCommand::DebuggerAssembleInstruction, address,
                instruction.toStdString());
        };
        connect(inline_assembler_button, &QPushButton::clicked,
                inline_assembler_dialog, assemble);
        connect(inline_assembler_opcode, &QLineEdit::returnPressed,
                inline_assembler_dialog, assemble);
        connect(close_button, &QPushButton::clicked,
                inline_assembler_dialog, &QDialog::close);
    }

    inline_assembler_address->set_hex_value(
        inline_assembler_follow_pc->isChecked() ? last_pc : initial_address);
    inline_assembler_dialog->show();
    inline_assembler_dialog->raise();
    inline_assembler_dialog->activateWindow();
    inline_assembler_opcode->selectAll();
    inline_assembler_opcode->setFocus();
}

void DebuggerWindow::find_instruction()
{
    find_instruction(debug_action_address());
}

void DebuggerWindow::find_instruction(word initial_address)
{
    if (find_instruction_dialog) return;

    QDialog dialog(this);
    find_instruction_dialog = &dialog;
    dialog.setWindowTitle(tr("Find op code"));
    dialog.setFont(debugger_ui_font());
    auto *layout = new QVBoxLayout(&dialog);
    layout->setSizeConstraint(QLayout::SetFixedSize);

    auto *find_group = new QGroupBox(tr("Find what:"), &dialog);
    auto *find_layout = new QGridLayout(find_group);
    find_layout->addWidget(new QLabel(tr("Op code:"), find_group), 0, 0);
    find_instruction_opcode = new QLineEdit(last_find_instruction, find_group);
    find_instruction_opcode->setMinimumWidth(
        find_instruction_opcode->fontMetrics().horizontalAdvance(
            QString(22, QLatin1Char('M'))));
    find_layout->addWidget(find_instruction_opcode, 0, 1);
    find_layout->addWidget(new QLabel(tr("From:"), find_group), 1, 0);
    find_instruction_address = new HexValueEdit(
        4, HexValueEdit::Access::Editable, find_group);
    find_instruction_address->set_hex_value(initial_address);
    find_layout->addWidget(find_instruction_address, 1, 1, Qt::AlignLeft);
    layout->addWidget(find_group);

    auto *buttons = new QDialogButtonBox(&dialog);
    find_instruction_button = buttons->addButton(
        tr("&Find"), QDialogButtonBox::ActionRole);
    QPushButton *cancel_button = buttons->addButton(
        QDialogButtonBox::Cancel);
    layout->addWidget(buttons);

    const auto find_next = [this] {
        bool valid = false;
        const word address = static_cast<word>(
            find_instruction_address->hex_value(&valid));
        const QString instruction = find_instruction_opcode->text().trimmed();
        if (!valid || instruction.isEmpty() || find_instruction_pending) {
            return;
        }
        find_instruction_pending = true;
        find_instruction_button->setEnabled(false);
        command_queue.push<CommandParameterDebuggerInstruction>(
            EmulationCommand::DebuggerFindInstruction, address,
            instruction.toStdString());
    };
    connect(find_instruction_button, &QPushButton::clicked,
            &dialog, find_next);
    connect(find_instruction_opcode, &QLineEdit::returnPressed,
            &dialog, find_next);
    connect(cancel_button, &QPushButton::clicked,
            &dialog, &QDialog::reject);

    find_instruction_opcode->selectAll();
    find_instruction_opcode->setFocus();
    dialog.exec();

    last_find_instruction = find_instruction_opcode->text();
    find_instruction_dialog = nullptr;
    find_instruction_address = nullptr;
    find_instruction_opcode = nullptr;
    find_instruction_button = nullptr;
    find_instruction_pending = false;
}

void DebuggerWindow::handle_instruction_result(
    const DebuggerInstructionResult& result)
{
    if (result.operation == DebuggerInstructionOperation::Assemble) {
        inline_assembler_pending = false;
        if (!inline_assembler_dialog) return;
        inline_assembler_button->setEnabled(true);
        if (result.success) {
            inline_assembler_address->set_hex_value(result.next_address);
        } else {
            QMessageBox::warning(
                inline_assembler_dialog, tr("Inline assembler"),
                QString::fromStdString(result.message));
        }
        inline_assembler_opcode->selectAll();
        inline_assembler_opcode->setFocus();
        return;
    }

    find_instruction_pending = false;
    if (!find_instruction_dialog) return;
    find_instruction_button->setEnabled(true);
    if (result.success) {
        find_instruction_address->set_hex_value(result.address);
    } else if (result.message == "Instruction not found.") {
        QMessageBox::information(
            find_instruction_dialog, tr("Find op code"),
            tr("Instruction not found."));
    } else {
        QMessageBox::warning(
            find_instruction_dialog, tr("Find op code"),
            QString::fromStdString(result.message));
    }
    find_instruction_opcode->selectAll();
    find_instruction_opcode->setFocus();
}

void DebuggerWindow::find_in_memory(word initial_address)
{
    QDialog dialog(this);
    dialog.setWindowTitle(tr("Find in memory"));
    auto *layout = new QVBoxLayout(&dialog);
    auto *find_group = new QGroupBox(tr("Find what:"), &dialog);
    auto *find_layout = new QGridLayout(find_group);
    find_layout->addWidget(new QLabel(tr("Pattern:"), find_group), 0, 0);
    auto *pattern = new QLineEdit(memory_find_pattern, find_group);
    find_layout->addWidget(pattern, 0, 1, 1, 2);
    find_layout->addWidget(new QLabel(tr("From:"), find_group), 1, 0);
    auto *from = new HexValueEdit(4, HexValueEdit::Access::Editable, find_group);
    from->set_hex_value(initial_address);
    find_layout->addWidget(from, 1, 1);
    auto *hex_code = new QRadioButton(tr("Hex code"), find_group);
    auto *characters = new QRadioButton(tr("Characters"), find_group);
    hex_code->setChecked(memory_find_hex);
    characters->setChecked(!memory_find_hex);
    find_layout->addWidget(hex_code, 1, 2);
    find_layout->addWidget(characters, 2, 2);
    layout->addWidget(find_group);

    auto *buttons = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    QPushButton *ok = buttons->button(QDialogButtonBox::Ok);
    const auto update_ok = [pattern, from, ok] {
        ok->setEnabled(!pattern->text().trimmed().isEmpty() &&
                       from->hasAcceptableInput());
    };
    connect(pattern, &QLineEdit::textChanged, &dialog, update_ok);
    connect(from, &QLineEdit::textChanged, &dialog, update_ok);
    update_ok();
    layout->addWidget(buttons);

    pattern->selectAll();
    pattern->setFocus();
    while (dialog.exec() == QDialog::Accepted) {
        memory_find_pattern = pattern->text();
        memory_find_hex = hex_code->isChecked();
        std::vector<byte> bytes;

        if (memory_find_hex) {
            QString compact;
            for (QChar character : pattern->text()) {
                if (character.isSpace()) continue;
                if (!((character >= QLatin1Char('0') && character <= QLatin1Char('9')) ||
                      (character.toUpper() >= QLatin1Char('A') &&
                       character.toUpper() <= QLatin1Char('F')))) {
                    compact.clear();
                    break;
                }
                compact += character;
            }
            if (compact.isEmpty() || (compact.size() & 1) != 0) {
                QMessageBox::warning(
                    &dialog, tr("Find in memory"),
                    tr("Enter complete hexadecimal byte pairs, optionally separated by spaces."));
                pattern->setFocus();
                continue;
            }
            bytes.reserve(static_cast<size_t>(compact.size() / 2));
            for (qsizetype position = 0; position < compact.size(); position += 2) {
                bytes.push_back(static_cast<byte>(
                    compact.mid(position, 2).toUInt(nullptr, 16)));
            }
        } else {
            const QByteArray text = pattern->text().toLatin1();
            bytes.assign(reinterpret_cast<const byte *>(text.constData()),
                         reinterpret_cast<const byte *>(text.constData()) + text.size());
        }

        if (bytes.empty() || bytes.size() > 0x10000u) {
            QMessageBox::warning(&dialog, tr("Find in memory"),
                                 tr("The search pattern is invalid or too long."));
            pattern->setFocus();
            continue;
        }

        bool valid = false;
        const word start = static_cast<word>(from->hex_value(&valid));
        if (!valid) continue;
        command_queue.push<CommandParameterDebuggerFindMemory>(
            EmulationCommand::DebuggerFindMemory, std::move(bytes), start);
        return;
    }
    memory_find_pattern = pattern->text();
    memory_find_hex = hex_code->isChecked();
}

void DebuggerWindow::goto_memory_address(word initial_address)
{
    const auto address = ask_hex_value(
        this, tr("Go to address"), tr("Set address:"), initial_address);
    if (address) hexdump_scrollbar->setValue(*address & 0xfff0);
}

void DebuggerWindow::save_memory_binary(word initial_address)
{
    const int visible_bytes = std::max(16, hexdump_scrollbar->pageStep());
    const word initial_end = static_cast<word>(std::min(
        0xffff, static_cast<int>(initial_address) + visible_bytes - 1));
    const auto range = ask_hex_value_range(
        this, tr("Save binary file from memory"),
        tr("From:"), tr("To:"), initial_address, initial_end);
    if (!range) return;

    QString filename = QFileDialog::getSaveFileName(
        this, tr("Save binary file from memory"), memory_binary_directory,
        tr("Binary files (*.bin);;All files (*)"));
    if (filename.isEmpty()) return;
    if (!filename.endsWith(QStringLiteral(".bin"), Qt::CaseInsensitive)) {
        filename += QStringLiteral(".bin");
    }
    memory_binary_directory = QFileInfo(filename).absolutePath();
    command_queue.push<CommandParameterDebuggerSaveMemory>(
        EmulationCommand::DebuggerSaveMemory,
        filename.toUtf8().toStdString(), range->from, range->to);
}

void DebuggerWindow::load_memory_binary(word initial_address)
{
    if (gdb_attached) return;
    const auto address = ask_hex_value(
        this, tr("Load binary file into memory"), tr("At:"), initial_address);
    if (!address) return;

    const QString filename = QFileDialog::getOpenFileName(
        this, tr("Load binary file into memory"), memory_binary_directory,
        tr("Binary files (*.bin *.BIN);;All files (*)"));
    if (filename.isEmpty()) return;
    QFile file(filename);
    if (!file.open(QIODevice::ReadOnly)) {
        QMessageBox::critical(this, tr("Cannot load binary"), file.errorString());
        return;
    }
    const QByteArray contents = file.readAll();
    std::vector<byte> data(
        reinterpret_cast<const byte *>(contents.constData()),
        reinterpret_cast<const byte *>(contents.constData()) + contents.size());
    if (data.empty()) {
        QMessageBox::critical(this, tr("Cannot load binary"),
                              tr("The binary file is empty."));
        return;
    }
    if (data.size() > 0x10000u - static_cast<size_t>(*address)) {
        QMessageBox::critical(
            this, tr("Cannot load binary"),
            tr("The binary file does not fit between %1 and FFFF.")
                .arg(*address, 4, 16, QLatin1Char('0')).toUpper());
        return;
    }

    memory_binary_directory = QFileInfo(filename).absolutePath();
    hexdump_scrollbar->setValue(*address & 0xfff0);
    command_queue.push<CommandParameterDebuggerLoadMemory>(
        EmulationCommand::DebuggerLoadMemory, std::move(data), *address);
}

void DebuggerWindow::toggle_breakpoint()
{
    if (gdb_attached) return;
    command_queue.push<CommandParameterDebuggerBreakpoint>(
        EmulationCommand::DebuggerToggleBreakpoint, debug_action_address());
}

void DebuggerWindow::clear_all_breakpoints()
{
    if (gdb_attached) return;
    command_queue.push(EmulationCommand::DebuggerClearBreakpoints);
}

void DebuggerWindow::send_memory_view_state()
{
    if (updating_memory_view) {
        return;
    }

    if (memory_write_button->isChecked()) {
        memory_view_state.view = DebuggerMemoryView::Write;
    } else if (memory_manual_button->isChecked()) {
        memory_view_state.view = DebuggerMemoryView::Manual;
    } else {
        memory_view_state.view = DebuggerMemoryView::Read;
    }
    memory_view_state.lower_rom_enabled = lower_rom_checkbox->isChecked();
    memory_view_state.upper_rom_enabled = upper_rom_checkbox->isChecked();
    memory_view_state.expansion_rom = static_cast<byte>(expansion_rom_combo->currentIndex());
    for (size_t page = 0; page < memory_view_state.pages.size(); ++page) {
        memory_view_state.pages[page] = static_cast<byte>(memory_page_combos[page]->currentIndex());
    }

    command_queue.push<CommandParameterDebuggerMemoryView>(
        EmulationCommand::DebuggerSetMemoryView, memory_view_state);
}

void DebuggerWindow::send_disc_view_state()
{
    if (updating_disc_view) {
        return;
    }
    command_queue.push<CommandParameterDebuggerDiscView>(
        EmulationCommand::DebuggerSetDiscView, disc_view_state);
}

void DebuggerWindow::update_disc_view(const DebuggerDiscSnapshot& snapshot)
{
    updating_disc_view = true;
    disc_view_state = snapshot.view;

    disc_drive->setCurrentIndex(disc_view_state.drive);
    disc_side->clear();
    for (int side = 0; side < snapshot.side_count; ++side) {
        disc_side->addItem(tr("Side %1").arg(side));
    }
    disc_track->clear();
    for (int track = 0; track < snapshot.track_count; ++track) {
        disc_track->addItem(tr("Track %1").arg(track));
    }
    if (snapshot.side_count > 0) {
        disc_side->setCurrentIndex(disc_view_state.side);
    }
    if (snapshot.track_count > 0) {
        disc_track->setCurrentIndex(disc_view_state.track);
    }

    const bool inserted = snapshot.inserted[disc_view_state.drive];
    const bool write_protected =
        inserted && snapshot.write_protected[disc_view_state.drive];
    disc_dump_total_lines = inserted ? (snapshot.track_size + 15) / 16 : 0;
    disc_side->setEnabled(inserted);
    disc_track->setEnabled(inserted);
    disc_read_only->setVisible(write_protected);
    const bool disc_editable =
        execution_mode == CPC::ExecutionMode::Paused && !gdb_attached && inserted &&
        !write_protected && snapshot.track_size > 0;
    disc_dump_view->set_byte_editing_enabled(
        disc_editable,
        disc_editable ? static_cast<unsigned int>(snapshot.track_size - 1) : 0);

    if (!inserted) {
        disc_message->setText(tr("No disc image."));
        disc_content->setCurrentIndex(0);
        disc_dump_scrollbar->setVisible(false);
        disc_dump_model->set_lines({});
    } else if (snapshot.track_size == 0) {
        disc_message->setText(tr("No data on this track."));
        disc_content->setCurrentIndex(0);
        disc_dump_scrollbar->setVisible(false);
        disc_dump_model->set_lines({});
    } else {
        disc_dump_model->set_lines(snapshot.lines);
        const int maximum = std::max(0, disc_dump_total_lines -
            disc_dump_view->fully_visible_line_count());
        disc_dump_scrollbar->setRange(0, maximum);
        disc_dump_scrollbar->setPageStep(std::max(1, disc_view_state.line_count - 1));
        disc_dump_scrollbar->setValue(disc_view_state.first_line);
        disc_dump_scrollbar->setVisible(true);
        disc_content->setCurrentIndex(1);
    }

    updating_disc_view = false;
}

void DebuggerWindow::update_memory_view(const DebuggerSnapshot& snapshot)
{
    updating_memory_view = true;
    memory_view_state = snapshot.memory_view;

    memory_read_button->setChecked(memory_view_state.view == DebuggerMemoryView::Read);
    memory_write_button->setChecked(memory_view_state.view == DebuggerMemoryView::Write);
    memory_manual_button->setChecked(memory_view_state.view == DebuggerMemoryView::Manual);
    lower_rom_checkbox->setChecked(memory_view_state.lower_rom_enabled);
    upper_rom_checkbox->setChecked(memory_view_state.upper_rom_enabled);
    expansion_rom_combo->setCurrentIndex(memory_view_state.expansion_rom);
    for (size_t page = 0; page < memory_view_state.pages.size(); ++page) {
        memory_page_combos[page]->setCurrentIndex(memory_view_state.pages[page]);
    }

    updating_memory_view = false;
}

void DebuggerWindow::set_rom_sources(const std::array<RomSource, 17>& sources)
{
    for (int rom = 0; rom < 16; ++rom) {
        const RomSource& source = sources[static_cast<size_t>(rom + 1)];
        QString name = tr("empty");
        if (!source.is_empty()) {
            name = QFileInfo(QString::fromUtf8(source.name.c_str()))
                       .completeBaseName().toUpper();
        }
        expansion_rom_combo->setItemText(
            rom, QStringLiteral("%1-%2")
                     .arg(rom, 2, 16, QLatin1Char('0')).toUpper().arg(name));
    }
}

void DebuggerWindow::apply_emulation_ui_state(const EmulationUiState& state)
{
    if (!gdb_attached && state.gdb_attached && inline_assembler_dialog) inline_assembler_dialog->close();
    gdb_attached = state.gdb_attached;
    execution_mode = state.execution_mode;
    if (!gdb_attached || execution_mode != CPC::ExecutionMode::Running) {
        remote_continue_hide_timer.stop();
    }
    update_controls();

    if (state.debugger.valid) {
        update_snapshot(state.debugger);
        if (state.debugger.stop && state.debugger.stop->watchpoint) {
            const auto& hit = *state.debugger.stop->watchpoint;
            const auto address = QStringLiteral("%1").arg(hit.address, 4, 16, QLatin1Char('0')).toUpper();
            QString description;
            switch (hit.type) {
                case CpcDebug::WatchpointType::Write: description = tr("Write watchpoint at %1").arg(address); break;
                case CpcDebug::WatchpointType::Read: description = tr("Read watchpoint at %1").arg(address); break;
                case CpcDebug::WatchpointType::Access: description = tr("Access watchpoint at %1").arg(address); break;
            }
            state_value->setText(gdb_attached ? tr("%1 (GDB control)").arg(description) : description);
        }
    }
    if (state.debugger_instruction_result) {
        handle_instruction_result(*state.debugger_instruction_result);
    }

    if (execution_mode == CPC::ExecutionMode::Running) {
        inline_assembler_pending = false;
        if (inline_assembler_button) inline_assembler_button->setEnabled(true);
        if (inline_assembler_dialog) inline_assembler_dialog->close();
        if (find_instruction_dialog) find_instruction_dialog->reject();
        if (!gdb_attached) {
            hide();
        } else if (isVisible() && !remote_continue_hide_timer.isActive()) {
            remote_continue_hide_timer.start();
        }
    } else if (execution_mode == CPC::ExecutionMode::Paused) {
        show();
        if (!gdb_attached) {
            raise();
            activateWindow();
        }
    }
}

void DebuggerWindow::update_controls()
{
    switch (execution_mode) {
        case CPC::ExecutionMode::Running: state_value->setText(tr("Running")); break;
        case CPC::ExecutionMode::Paused: state_value->setText(tr("Paused")); break;
        case CPC::ExecutionMode::StepInto: state_value->setText(tr("Step Into")); break;
        case CPC::ExecutionMode::StepOver: state_value->setText(tr("Step Over")); break;
        case CPC::ExecutionMode::StepOut: state_value->setText(tr("Step Out")); break;
    }

    if (gdb_attached) {
        if (execution_mode == CPC::ExecutionMode::Paused) state_value->setText(tr("Paused (GDB control)"));
        if (execution_mode == CPC::ExecutionMode::Running) state_value->setText(tr("Running (GDB control)"));
    }
    const bool registers_editable = execution_mode == CPC::ExecutionMode::Paused && !gdb_attached;
    for (HexValueEdit *value : register_values) {
        if (!value) continue;
        value->setReadOnly(!registers_editable);
        value->setFocusPolicy(registers_editable ? Qt::StrongFocus : Qt::NoFocus);
    }
    flags_value->setReadOnly(!registers_editable);
    flags_value->setFocusPolicy(registers_editable ? Qt::StrongFocus : Qt::NoFocus);

    for (HexValueEdit *value : crtc_register_values) {
        if (!value) continue;
        value->setReadOnly(!registers_editable);
        value->setFocusPolicy(registers_editable ? Qt::StrongFocus : Qt::NoFocus);
    }
    for (HexValueEdit *value : psg_register_values) {
        if (!value) continue;
        value->setReadOnly(!registers_editable);
        value->setFocusPolicy(registers_editable ? Qt::StrongFocus : Qt::NoFocus);
    }
    for (HexValueEdit *value : ppi_register_values) {
        if (!value) continue;
        value->setReadOnly(!registers_editable);
        value->setFocusPolicy(registers_editable ? Qt::StrongFocus : Qt::NoFocus);
    }
    for (HexValueEdit *value : gate_array_palette_values) {
        if (!value) continue;
        value->setReadOnly(!registers_editable);
        value->setFocusPolicy(registers_editable ? Qt::StrongFocus : Qt::NoFocus);
    }
    gate_array_mode_value->setReadOnly(!registers_editable);
    gate_array_mode_value->setFocusPolicy(
        registers_editable ? Qt::StrongFocus : Qt::NoFocus);
    hexdump_view->set_byte_editing_enabled(registers_editable, 0xffff);
    if (!registers_editable) {
        disc_dump_view->set_byte_editing_enabled(false, 0);
    }

    QCheckBox *periphery_switches[] = {
        periphery_lower_rom_disabled,
        periphery_upper_rom_disabled,
        tape_motor_on,
        fdc_motor_on
    };
    for (QCheckBox *checkbox : periphery_switches) {
        checkbox->setFocusPolicy(
            registers_editable ? Qt::StrongFocus : Qt::NoFocus);
        checkbox->setAttribute(
            Qt::WA_TransparentForMouseEvents, !registers_editable);
    }
}

void DebuggerWindow::update_snapshot(const DebuggerSnapshot& snapshot)
{
    last_pc = snapshot.pc;
    if (inline_assembler_dialog && inline_assembler_dialog->isVisible() &&
        inline_assembler_follow_pc->isChecked() &&
        !inline_assembler_pending) {
        inline_assembler_address->set_hex_value(last_pc);
    }

    const auto update_register = [this](RegisterIndex index, unsigned int value) {
        if (!register_values[index]->hasFocus()) {
            register_values[index]->set_hex_value(value);
        }
    };
    update_register(RegAF, snapshot.af);
    update_register(RegHL, snapshot.hl);
    update_register(RegDE, snapshot.de);
    update_register(RegBC, snapshot.bc);
    update_register(RegIX, snapshot.ix);
    update_register(RegIY, snapshot.iy);
    update_register(RegAFAlt, snapshot.af_alt);
    update_register(RegHLAlt, snapshot.hl_alt);
    update_register(RegDEAlt, snapshot.de_alt);
    update_register(RegBCAlt, snapshot.bc_alt);
    update_register(RegSP, snapshot.sp);
    update_register(RegPC, snapshot.pc);
    update_register(RegI, snapshot.i);
    update_register(RegR, snapshot.r);
    update_register(RegIM, snapshot.im);
    register_values[RegIM]->set_alert(!snapshot.iff1);
    register_values[RegIM]->setToolTip(
        tr("IFF1: %1   IFF2: %2").arg(snapshot.iff1 ? 1 : 0).arg(snapshot.iff2 ? 1 : 0));
    if (!flags_value->hasFocus()) flags_value->set_binary_value(snapshot.flags);
    for (size_t index = 0; index < crtc_register_values.size(); ++index) {
        if (!crtc_register_values[index]->hasFocus())
            crtc_register_values[index]->set_hex_value(snapshot.crtc_registers[index]);
        crtc_register_values[index]->set_highlighted(
            snapshot.crtc_selected_register == static_cast<byte>(index));
    }
    for (size_t index = 0; index < psg_register_values.size(); ++index) {
        if (!psg_register_values[index]->hasFocus())
            psg_register_values[index]->set_hex_value(snapshot.psg_registers[index]);
        psg_register_values[index]->set_highlighted(
            snapshot.psg_selected_register == static_cast<byte>(index));
    }
    const byte ppi_values[] = {
        snapshot.ppi_port_a, snapshot.ppi_port_b,
        snapshot.ppi_port_c, snapshot.ppi_control
    };
    for (size_t index = 0; index < ppi_register_values.size(); ++index) {
        if (!ppi_register_values[index]->hasFocus()) {
            ppi_register_values[index]->set_hex_value(ppi_values[index]);
        }
    }
    vdu_values[0]->set_hex_value(snapshot.vdu_char_count);
    vdu_values[1]->setText(QString::number(snapshot.vdu_scanline));
    vdu_values[2]->set_hex_value(snapshot.vdu_memory_address);
    vdu_values[3]->set_hex_value(snapshot.vdu_hsync_count);
    vdu_values[3]->set_highlighted(snapshot.vdu_hsync_active);
    vdu_values[4]->set_hex_value(snapshot.vdu_vsync_count);
    vdu_values[4]->set_highlighted(snapshot.vdu_vsync_active);

    for (size_t index = 0; index < gate_array_palette_values.size(); ++index) {
        if (!gate_array_palette_values[index]->hasFocus())
            gate_array_palette_values[index]->set_hex_value(snapshot.gate_array_palette[index]);
        gate_array_palette_values[index]->set_highlighted(
            snapshot.gate_array_selected_pen == static_cast<byte>(index));

        const rgb_t& colour = snapshot.gate_array_colours[index];
        QPalette palette = gate_array_colour_values[index]->palette();
        palette.setColor(QPalette::Window, QColor(colour.r, colour.g, colour.b));
        gate_array_colour_values[index]->setPalette(palette);
    }
    if (!gate_array_mode_value->hasFocus())
        gate_array_mode_value->set_hex_value(snapshot.gate_array_screen_mode);

    periphery_lower_rom_disabled->setChecked(snapshot.lower_rom_disabled);
    periphery_upper_rom_disabled->setChecked(snapshot.upper_rom_disabled);
    for (size_t index = 0; index < periphery_memory_pages.size(); ++index) {
        const byte page = snapshot.memory_write_pages[index];
        periphery_memory_pages[index]->setText(
            tr("Bank %1 / Block %2").arg(page / 4).arg(page & 3));
    }

    tape_motor_on->setChecked(snapshot.tape_motor_on);
    tape_strobe->setText(snapshot.tape_strobe_high ? tr("High") : tr("Low"));
    tape_current_block->setText(QString::number(snapshot.tape_current_block));
    tape_block_length->setText(QString::number(snapshot.tape_block_length));
    {
        const QSignalBlocker blocker(tape_block);
        tape_block->clear();
        if (snapshot.tape_blocks.empty()) {
            tape_block->addItem(QString::fromStdString(
                snapshot.tape_block_description));
        } else {
            for (const std::string& description : snapshot.tape_blocks) {
                tape_block->addItem(QString::fromStdString(description));
            }
            if (snapshot.tape_current_block >= 0 &&
                snapshot.tape_current_block < tape_block->count()) {
                tape_block->setCurrentIndex(snapshot.tape_current_block);
            }
        }
    }
    const bool tape_block_editable =
        execution_mode == CPC::ExecutionMode::Paused && !gdb_attached &&
        snapshot.tape_inserted && !snapshot.tape_blocks.empty();
    tape_block->setEnabled(tape_block_editable);
    tape_block->setFocusPolicy(
        tape_block_editable ? Qt::StrongFocus : Qt::NoFocus);
    tape_block->setAttribute(
        Qt::WA_TransparentForMouseEvents, !tape_block_editable);

    fdc_motor_on->setChecked(snapshot.fdc_motor_on);
    fdc_command->setText(QString::fromStdString(snapshot.fdc_command));
    fdc_direction->setText(QString::fromStdString(snapshot.fdc_direction));
    fdc_phase->setText(QString::fromStdString(snapshot.fdc_phase));
    for (size_t drive = 0; drive < fdc_side.size(); ++drive) {
        fdc_side[drive]->setText(QString::number(snapshot.fdc_side[drive]));
        fdc_track[drive]->setText(QString::number(snapshot.fdc_track[drive]));
        fdc_sector[drive]->setText(QString::number(snapshot.fdc_sector[drive]));
    }
    update_disc_view(snapshot.disc);

    beam_x_value->setText(QString::number(snapshot.beam_x));
    beam_y_value->setText(QString::number(snapshot.beam_y));
    update_memory_view(snapshot);

    disassembly_model->set_lines(snapshot.disassembly);
    if (!snapshot.disassembly.empty()) {
        const QSignalBlocker blocker(disassembly_scrollbar);
        disassembly_scrollbar->setValue(snapshot.disassembly.front().address);
    }

    stack_model->set_lines(snapshot.stack);
    if (!snapshot.stack.empty()) {
        const QSignalBlocker blocker(stack_scrollbar);
        stack_scrollbar->setValue(snapshot.stack.front().address);
    }

    hexdump_model->set_lines(snapshot.hexdump);
    if (!snapshot.hexdump.empty()) {
        const QSignalBlocker blocker(hexdump_scrollbar);
        hexdump_scrollbar->setValue(snapshot.hexdump.front().address);
    }
}

void DebuggerWindow::closeEvent(QCloseEvent *event)
{
    if (execution_mode == CPC::ExecutionMode::Paused && !gdb_attached) {
        command_queue.push(EmulationCommand::Run);
    }
    event->accept();
}
