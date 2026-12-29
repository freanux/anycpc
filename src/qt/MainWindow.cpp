#include "MainWindow.hpp"
#include "GdbTcpServer.hpp"
#include "ui_MainWindow.h" // IWYU pragma: keep
#include "CpcDisplayWindow.hpp"
#include "CpcDisplayRenderer.hpp"
#include "CRTC.hpp"
#include "DebuggerWindow.hpp"
#include "EmulationSpeedDialog.hpp"
#include "EmulationThread.hpp"
#include "HexValueEdit.hpp"
#include "KeyboardMappingDialog.hpp"
#include "JoystickConfigurationDialog.hpp"
#include "MonitorSettingsDialog.hpp"
#include "RomSettingsDialog.hpp"
#include "ZipReader.hpp"
#include "VDU.hpp"

#include <QVBoxLayout>
#include <QAction>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QApplication>
#include <QKeyEvent>
#include <QKeySequence>
#include <QFileDialog>
#include <QFile>
#include <QFontDatabase>
#include <QActionGroup>
#include <QByteArray>
#include <QDialog>
#include <QDialogButtonBox>
#include <QCheckBox>
#include <QComboBox>
#include <QCursor>
#include <QFormLayout>
#include <QFileInfo>
#include <QFrame>
#include <QHBoxLayout>
#include <QIcon>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QProxyStyle>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSize>
#include <QSpinBox>
#include <QStatusBar>
#include <QStyle>
#include <QTimer>
#include <QToolButton>

#include <algorithm>

namespace {

constexpr size_t MaximumArchiveMediaSize = 128 * 1024 * 1024;
const QSize NativeDisplaySize(VDU::ScreenWidth, VDU::ScreenHeight);
const QSize DefaultDisplaySize = NativeDisplaySize * 2;

bool gt_reference_aspect_enabled(const EmulationUiState& state)
{
    return state.monitor_type != MonitorType::CtmColour && state.monitor_settings.aperture.gt_reference_aspect;
}

QSize with_gt_reference_aspect(const QSize& size)
{
    return {std::max(1, qRound(size.width() * GtReferenceWidthScale)), size.height()};
}

class CpcMenuBarStyle final : public QProxyStyle
{
public:
    int styleHint(StyleHint hint, const QStyleOption *option,
                  const QWidget *widget, QStyleHintReturn *return_data) const override
    {
        // Left Alt is the default CPC COPY key.
        if (hint == QStyle::SH_MenuBar_AltKeyNavigation) {
            return 0;
        }
        return QProxyStyle::styleHint(hint, option, widget, return_data);
    }
};

}

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
    , frame_exchange(CRTC::VideoWidth, CRTC::VideoHeight)
    , display_window(new CpcDisplayWindow(input_queue))
    , display_renderer(new CpcDisplayRenderer(*display_window, frame_exchange,
                                               this))
    , display_container(nullptr)
    , emulation_thread(nullptr)
    , debugger_window(new DebuggerWindow(emulation_command_queue, this))
    , gdb_port(settings.gdb_port())
    , selected_model(settings.model_type())
    , selected_crtc_type(settings.crtc_type())
    , configuration_restored(false)
    , autotype_dialog(nullptr)
    , autotype_text_edit(nullptr)
    , joystick_configuration_dialog(nullptr)
    , fullscreen(false)
    , fullscreen_fit_to_screen(settings.fullscreen_fit_to_screen())
{
    ui->setupUi(this);
    settings.set_model_type(selected_model);
    emulation_ui_state.monitor_type = settings.monitor_type();
    emulation_ui_state.monitor_settings = settings.monitor_settings();
    debugger_window->set_rom_sources(active_machine.roms);

    qApp->installEventFilter(this);

    display_container = QWidget::createWindowContainer(display_window, ui->centralwidget);
    display_container->setFocusPolicy(Qt::StrongFocus);
    display_container->setFocus();
    display_window->requestActivate();

    ui->centralwidget->setStyleSheet("background-color: black;");
    display_container->setStyleSheet("background-color: black;");

    emulation_thread = new EmulationThread(input_queue, frame_exchange,
                                           emulation_command_queue, selected_crtc_type, this);
    connect(emulation_thread, &QThread::finished, this, &MainWindow::stop_gdb_server);
    connect(emulation_thread, &EmulationThread::frame_ready,
            display_renderer, &CpcDisplayRenderer::schedule_frame,
            Qt::QueuedConnection);
    connect(display_window, &CpcDisplayWindow::render_requested,
            display_renderer, [this] {
                if (display_window->isExposed()) display_renderer->present_latest_frame();
            });
    connect(display_window, &CpcDisplayWindow::key_event_enqueued, this, [this] {
        // Paused emulation has no periodic frame in which to consume input.
        if (emulation_thread->isRunning() &&
            emulation_ui_state.execution_mode == CPC::ExecutionMode::Paused) {
            emulation_command_queue.push(EmulationCommand::RefreshDisplay);
        }
    });
    connect(emulation_thread, &EmulationThread::ui_state_changed, this, &MainWindow::apply_emulation_ui_state, Qt::QueuedConnection);
    connect(emulation_thread, &EmulationThread::runtime_status_changed,
            this, &MainWindow::apply_runtime_status, Qt::QueuedConnection);
    connect(emulation_thread, &EmulationThread::message_box_requested, this, &MainWindow::show_message_box, Qt::QueuedConnection);
    connect(display_renderer, &CpcDisplayRenderer::message_box_requested,
            this, &MainWindow::show_message_box, Qt::QueuedConnection);
    connect(emulation_thread, &EmulationThread::disk_changed, this,
            [this](int drive, bool inserted, const QString& filename,
                   const QString& archive_member) {
                const MediaSource source{
                    filename.toUtf8().toStdString(),
                    archive_member.toUtf8().toStdString()
                };
                archive_disk_inserted[drive] =
                    inserted && source.is_archive_member();
                settings.set_disk_source(drive, inserted ? source : MediaSource{});
            }, Qt::QueuedConnection);
    connect(emulation_thread, &EmulationThread::tape_changed, this,
            [this](bool inserted, const QString& filename,
                   const QString& archive_member) {
                const MediaSource source{
                    filename.toUtf8().toStdString(),
                    archive_member.toUtf8().toStdString()
                };
                settings.set_tape_source(inserted ? source : MediaSource{});
            }, Qt::QueuedConnection);
    connect(emulation_thread, &EmulationThread::machine_configuration_changed, this,
            [this](bool applied, const MachineConfiguration& configuration, bool user_edit) {
                active_machine = configuration;
                if (applied) {
                    selected_model = configuration.model;
                    if (user_edit) {
                        settings.set_custom_configuration(configuration);
                    } else {
                        settings.set_model_type(selected_model);
                    }
                }
                debugger_window->set_rom_sources(configuration.roms);
                machine_configuration_pending = false;
                update_machine_actions();
            }, Qt::QueuedConnection);
    connect(emulation_thread, &EmulationThread::joystick_state_changed, this,
            [this](const JoystickSnapshot& snapshot) {
                joystick_snapshot = snapshot;
                if (joystick_configuration_dialog) {
                    joystick_configuration_dialog->set_joystick_snapshot(snapshot);
                }
            }, Qt::QueuedConnection);

    connect(display_window, &CpcDisplayWindow::surface_exposed, this, [this] {
        if (!emulation_thread->isRunning()) {
            if (!display_renderer->initialize()) return;
            const auto configuration = settings.machine_configuration(selected_model);
            machine_configuration_pending = true;
            update_machine_actions();
            emulation_command_queue.push<CommandParameterMachineConfiguration>(
                EmulationCommand::SetMachineConfiguration, configuration);
            if (!configuration_restored) {
                restore_configuration();
                configuration_restored = true;
            }
            emulation_thread->start();
            if (gdb_server) gdb_server->resume_accepting();
        } else {
            display_renderer->schedule_frame();
            if (emulation_ui_state.execution_mode == CPC::ExecutionMode::Paused) {
                emulation_command_queue.push(EmulationCommand::RefreshDisplay);
            }
        }
    });
    connect(display_window, &CpcDisplayWindow::surface_resized, this, [this] {
        if (emulation_thread->isRunning()) {
            emulation_command_queue.push(EmulationCommand::RefreshDisplay);
        }
    });

    create_menus();
    update_machine_actions();
    create_status_bar();

    actions.hide_menu_bar_in_fullscreen->setChecked(
        settings.hide_menu_bar_in_fullscreen());
    actions.hide_status_bar_in_fullscreen->setChecked(
        settings.hide_status_bar_in_fullscreen());
    actions.hide_mouse_pointer->setChecked(
        settings.hide_mouse_pointer());

    // Include the menu and status bars in the initial 2x display size.
    ui->centralwidget->setMinimumSize(DefaultDisplaySize);
    resize(minimumSizeHint());
    apply_window_size_constraints();
    update_display_geometry();

    if (settings.fullscreen()) {
        QTimer::singleShot(0, this, [this] {
            set_fullscreen(true, fullscreen_fit_to_screen);
        });
    }
}

MainWindow::~MainWindow()
{
    qApp->removeEventFilter(this);
    stop_gdb_server();

    if (emulation_thread->isRunning()) {
        emulation_command_queue.push(EmulationCommand::Shutdown);
        emulation_thread->wait();
    }

    // Consume a final queued frame (notably a requested screenshot) while the
    // surface and GUI-thread OpenGL context are still alive.
    display_renderer->present_latest_frame();
    display_renderer->shutdown();
    delete display_renderer;
    display_renderer = nullptr;
    delete emulation_thread;
    emulation_thread = nullptr;

    delete ui;
}

void MainWindow::start_gdb_server(uint16_t port)
{
    if (gdb_server) return;

    // Late replies from an old connection must never match a restarted listener.
    gdb_server = std::make_unique<GdbRsp::TcpServer>(port, GdbRsp::TcpServer::Callbacks{
        [this](uint64_t id) {
            last_gdb_session_id = id;
            emulation_thread->attach_gdb(id);
        },
        [this](uint64_t id, GdbRsp::Request request) { emulation_thread->request_gdb(id, std::move(request)); },
        [this](uint64_t id) { emulation_thread->disconnect_gdb(id); }
    }, last_gdb_session_id);
    if (!emulation_thread->isRunning()) gdb_server->pause_accepting();
    connect(emulation_thread, &EmulationThread::gdb_event, gdb_server.get(),
            [server = gdb_server.get()](uint64_t id, const GdbRsp::Event& event) {
                if (const auto* result = std::get_if<GdbRsp::Result>(&event)) server->complete(id, *result);
                else if (const auto* stop = std::get_if<GdbRsp::Stop>(&event)) server->stopped(id, *stop);
                else server->attached(id);
            }, Qt::QueuedConnection);

    gdb_port = port;
    gdb_status->setText(tr("GDB listening"));
    gdb_status->setStyleSheet(QStringLiteral("color: #767676;"));
    gdb_status->setToolTip(QStringLiteral("%1:%2").arg(gdb_server->address().toString()).arg(gdb_server->port()));
    update_gdb_server_actions();
}

void MainWindow::stop_gdb_server()
{
    gdb_server.reset();
    update_gdb_server_actions();
}

void MainWindow::update_gdb_server_actions()
{
    const bool running = bool(gdb_server);
    actions.gdb_start->setEnabled(!running);
    actions.gdb_stop->setEnabled(running);
    gdb_status->setVisible(running);
    gdb_status_separator->setVisible(running);
}

void MainWindow::open_gdb_start_dialog()
{
    QDialog dialog(this);
    dialog.setWindowTitle(tr("Start GDB Server"));

    auto *layout = new QVBoxLayout(&dialog);
    auto *form = new QFormLayout;
    auto *port = new QSpinBox(&dialog);
    port->setRange(1, 65535);
    port->setValue(gdb_port);
    form->addRow(tr("Port:"), port);
    layout->addLayout(form);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, &dialog);
    auto *start = buttons->addButton(tr("Start"), QDialogButtonBox::AcceptRole);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    connect(port->findChild<QLineEdit *>(), &QLineEdit::textChanged, &dialog, [port, start] {
        start->setEnabled(port->hasAcceptableInput());
    });
    layout->addWidget(buttons);
    layout->setSizeConstraint(QLayout::SetFixedSize);
    port->setFocus();
    port->selectAll();

    if (dialog.exec() != QDialog::Accepted) return;

    try {
        const auto selected_port = static_cast<uint16_t>(port->value());
        start_gdb_server(selected_port);
        settings.set_gdb_port(selected_port);
    } catch (const std::exception& error) {
        QMessageBox::critical(this, tr("Cannot start GDB server"), QString::fromUtf8(error.what()));
    }
}

bool MainWindow::eventFilter(QObject* watched, QEvent* event)
{
    if (event->type() == QEvent::Resize && watched == ui->centralwidget && display_container) {
        update_display_geometry();
    }

    // Keine CPC-Eingaben während Dialogen oder geöffneten Menüs.
    if (QApplication::activeModalWidget() ||
        QApplication::activePopupWidget()) {
        return false;
    }

    if (!isActiveWindow()) {
        if (QApplication::activeWindow() &&
            (event->type() == QEvent::KeyPress ||
             event->type() == QEvent::KeyRelease)) {
            auto *key_event = static_cast<QKeyEvent *>(event);
            // Num Lock selects the CPC keyboard layer even while the debugger
            // window owns the application focus.
            if (CpcDisplayWindow::is_keyboard_layer_key(key_event)) {
                display_window->enqueue_key_event(
                    key_event, event->type() == QEvent::KeyPress);
                event->accept();
                return true;
            }
            if (event->type() == QEvent::KeyPress) {
                return trigger_function_shortcut(key_event);
            }
        }
        return false;
    }

    switch (event->type()) {
    case QEvent::KeyPress:
    case QEvent::KeyRelease: {
        auto *key_event = static_cast<QKeyEvent *>(event);
        display_window->enqueue_key_event(
            key_event, event->type() == QEvent::KeyPress);
        if (CpcDisplayWindow::is_keyboard_layer_key(key_event)) {
            // Num Lock is a AnyCPC control key. Consuming it here prevents the
            // same physical event from being queued again while Qt propagates
            // it through the native-window/widget hierarchy.
            event->accept();
            return true;
        }
        break;
    }

    default:
        break;
    }

    // Qt darf Alt-F4 und Shortcuts weiterhin verarbeiten.
    return false;
}

bool MainWindow::trigger_function_shortcut(QKeyEvent *event)
{
    QAction *function_actions[] = {
        actions.insert_disc_a, actions.insert_disc_b,
        actions.remove_disc_a, actions.remove_disc_b,
        actions.emulation_go, actions.emulation_break,
        actions.debug_step_into, actions.debug_step_over,
        actions.debug_step_out, actions.debug_toggle_breakpoint,
        actions.emulation_speed,
        actions.insane_mode,
        actions.reset, actions.roms, actions.mon_ctm_colour, actions.mon_green,
        actions.mon_grayscale, actions.mon_amber,
        actions.autotype_start, actions.save_screenshot,
        actions.save_raw_screenshot, actions.toggle_fullscreen,
        actions.hide_menu_bar_in_fullscreen,
        actions.hide_status_bar_in_fullscreen
    };

    const QKeySequence pressed(static_cast<int>(event->modifiers()) | event->key());
    for (QAction *action : function_actions) {
        if (action && action->isEnabled() &&
            action->shortcut().matches(pressed) == QKeySequence::ExactMatch) {
            action->trigger();
            event->accept();
            return true;
        }
    }
    return false;
}

void MainWindow::create_menus() {
    auto *bar = menuBar();
    auto *menu_style = new CpcMenuBarStyle;
    menu_style->setParent(bar);
    bar->setStyle(menu_style);

    // **** FILE ****
    auto *file_menu = bar->addMenu(tr("File"));

    auto *drive_a_menu = file_menu->addMenu(tr("Drive &A..."));

    actions.insert_disc_a = drive_a_menu->addAction(tr("Insert disc..."));
    actions.insert_disc_a->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_F1));
    connect(actions.insert_disc_a, &QAction::triggered, this, [this] { open_disc_dialog(0); });
    actions.insert_blank_disc_a = drive_a_menu->addAction(tr("Insert blank disc..."));
    connect(actions.insert_blank_disc_a, &QAction::triggered, this,
            [this] { open_blank_disc_dialog(0); });
    actions.remove_disc_a = drive_a_menu->addAction(tr("Remove disc"));
    actions.remove_disc_a->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_F3));
    connect(actions.remove_disc_a, &QAction::triggered, this, [this] { emulation_command_queue.push<CommandParameterEjectDisk>(EmulationCommand::EjectDisk, 0); });
    drive_a_menu->addSeparator();
    actions.write_protected_disc_a = drive_a_menu->addAction(tr("Write protected"));
    actions.write_protected_disc_a->setCheckable(true);
    actions.write_protected_disc_a->setEnabled(false);

    auto *drive_b_menu = file_menu->addMenu(tr("Drive &B..."));
    actions.insert_disc_b = drive_b_menu->addAction(tr("Insert disc..."));
    actions.insert_disc_b->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_F2));
    connect(actions.insert_disc_b, &QAction::triggered, this, [this] { open_disc_dialog(1); });
    actions.insert_blank_disc_b = drive_b_menu->addAction(tr("Insert blank disc..."));
    connect(actions.insert_blank_disc_b, &QAction::triggered, this,
            [this] { open_blank_disc_dialog(1); });
    actions.remove_disc_b = drive_b_menu->addAction(tr("Remove disc"));
    actions.remove_disc_b->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_F4));
    connect(actions.remove_disc_b, &QAction::triggered, this, [this] { emulation_command_queue.push<CommandParameterEjectDisk>(EmulationCommand::EjectDisk, 1); });
    drive_b_menu->addSeparator();
    actions.write_protected_disc_b = drive_b_menu->addAction(tr("Write protected"));
    actions.write_protected_disc_b->setCheckable(true);
    actions.write_protected_disc_b->setEnabled(false);

    const auto set_disk_write_protected = [this](int drive, bool enabled) {
        settings.set_disk_write_protected(drive, enabled);
        emulation_command_queue.push<CommandParameterDiskWriteProtected>(
            EmulationCommand::SetDiskWriteProtected, drive, enabled);
    };
    connect(actions.write_protected_disc_a, &QAction::toggled, this,
            [set_disk_write_protected](bool enabled) {
                set_disk_write_protected(0, enabled);
            });
    connect(actions.write_protected_disc_b, &QAction::toggled, this,
            [set_disk_write_protected](bool enabled) {
                set_disk_write_protected(1, enabled);
            });

    file_menu->addSeparator();

    auto *tape_menu = file_menu->addMenu(tr("Cassette &deck..."));
    actions.tape_insert = tape_menu->addAction(tr("&Insert tape..."));
    connect(actions.tape_insert, &QAction::triggered, this, [this] { open_tape_dialog(); });
    actions.tape_eject = tape_menu->addAction(tr("&Eject tape"));
    connect(actions.tape_eject, &QAction::triggered, this, [this] { emulation_command_queue.push(EmulationCommand::EjectTape); });
    tape_menu->addSeparator();

    actions.tape_rewind = tape_menu->addAction(tr("Re&wind tape"));
    connect(actions.tape_rewind, &QAction::triggered, this, [this] { emulation_command_queue.push(EmulationCommand::RewindTape); });

    actions.tape_play = tape_menu->addAction(tr("Press &PLAY"));
    connect(actions.tape_play, &QAction::triggered, this, [this] { emulation_command_queue.push(EmulationCommand::PlayTape); });

    actions.tape_stop = tape_menu->addAction(tr("Press &STOP"));
    connect(actions.tape_stop, &QAction::triggered, this, [this] { emulation_command_queue.push(EmulationCommand::StopTape); });

    file_menu->addSeparator();


    actions.load_snapshot = file_menu->addAction(tr("&Load snapshot..."));
    connect(actions.load_snapshot, &QAction::triggered,
            this, &MainWindow::open_snapshot_dialog);

    auto *save_snapshot_menu = file_menu->addMenu(tr("&Save snapshot..."));
    auto *save_snapshot_64 = save_snapshot_menu->addAction(tr("&64 KB..."));
    connect(save_snapshot_64, &QAction::triggered, this,
            [this] { save_snapshot_dialog(64); });
    auto *save_snapshot_128 = save_snapshot_menu->addAction(tr("&128 KB..."));
    connect(save_snapshot_128, &QAction::triggered, this,
            [this] { save_snapshot_dialog(128); });

    actions.load_binary = file_menu->addAction(tr("Load &binary..."));
    connect(actions.load_binary, &QAction::triggered,
            this, &MainWindow::open_binary_dialog);

    file_menu->addSeparator();

    auto *screenshot_menu = file_menu->addMenu(tr("Sc&reenshot..."));
    actions.save_screenshot = screenshot_menu->addAction(tr("&Save screenshot..."));
    actions.save_screenshot->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_F8));
    connect(actions.save_screenshot, &QAction::triggered, this,
            [this] { save_screenshot_dialog(false); });
    actions.save_raw_screenshot = screenshot_menu->addAction(tr("Save &raw screenshot..."));
    actions.save_raw_screenshot->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_F9));
    connect(actions.save_raw_screenshot, &QAction::triggered, this,
            [this] { save_screenshot_dialog(true); });

    file_menu->addSeparator();

    auto *autotype_menu = file_menu->addMenu(tr("&Autotype..."));
    actions.autotype_start = autotype_menu->addAction(tr("&Start autotype..."));
    actions.autotype_start->setShortcut(QKeySequence(Qt::Key_F11));
    connect(actions.autotype_start, &QAction::triggered,
            this, &MainWindow::open_autotype_dialog);
    actions.autotype_stop = autotype_menu->addAction(tr("S&top autotype"));
    connect(actions.autotype_stop, &QAction::triggered, this, [this] {
        emulation_command_queue.push(EmulationCommand::StopAutotype);
    });

    file_menu->addSeparator();
    auto *quit_action = file_menu->addAction(tr("&Quit emulator"));
    quit_action->setShortcut(QKeySequence(Qt::ALT | Qt::Key_F4));
    connect(quit_action, &QAction::triggered, this, &QWidget::close);

    // **** DEBUG ****
    auto *debug_menu = bar->addMenu(tr("Debug"));

    auto *debug_options_menu = debug_menu->addMenu(tr("D&ebug options..."));
    auto *disassembly_platform_group = new QActionGroup(this);
    disassembly_platform_group->setExclusive(true);

    actions.debug_disassemble_z80 = debug_options_menu->addAction(
        tr("Disassemble &Zilog Z80 code (Multilayer)"));
    actions.debug_disassemble_z80->setCheckable(true);
    disassembly_platform_group->addAction(actions.debug_disassemble_z80);

    actions.debug_disassemble_8080 = debug_options_menu->addAction(
        tr("Disassemble &Intel 8080 code (Singlelayer)"));
    actions.debug_disassemble_8080->setCheckable(true);
    disassembly_platform_group->addAction(actions.debug_disassemble_8080);

    debug_options_menu->addSeparator();
    actions.debug_disassembly_capital = debug_options_menu->addAction(
        tr("Disassembly in &capital letters"));
    actions.debug_disassembly_capital->setCheckable(true);
    actions.debug_disassembly_use_db = debug_options_menu->addAction(
        tr("Use &DB instead of mnemonic substitutes"));
    actions.debug_disassembly_use_db->setCheckable(true);

    const DebuggerDisassemblySettings debugger_settings =
        settings.debugger_disassembly_settings();
    actions.debug_disassemble_z80->setChecked(
        debugger_settings.platform == DebuggerDisassemblyPlatform::ZilogZ80);
    actions.debug_disassemble_8080->setChecked(
        debugger_settings.platform == DebuggerDisassemblyPlatform::Intel8080);
    actions.debug_disassembly_capital->setChecked(debugger_settings.capital);
    actions.debug_disassembly_use_db->setChecked(debugger_settings.use_db);

    connect(disassembly_platform_group, &QActionGroup::triggered,
            this, [this] { apply_debugger_disassembly_settings(); });
    connect(actions.debug_disassembly_capital, &QAction::triggered,
            this, [this] { apply_debugger_disassembly_settings(); });
    connect(actions.debug_disassembly_use_db, &QAction::triggered,
            this, [this] { apply_debugger_disassembly_settings(); });

    auto *gdb_menu = debug_menu->addMenu(tr("GDB Server"));
    actions.gdb_start = gdb_menu->addAction(tr("Start..."), this, &MainWindow::open_gdb_start_dialog);
    actions.gdb_stop = gdb_menu->addAction(tr("Stop"), this, &MainWindow::stop_gdb_server);

    debug_menu->addSeparator();

    actions.debug_step_into = debug_menu->addAction(tr("Step &into"));
    actions.debug_step_into->setShortcut(QKeySequence(Qt::Key_F8));
    connect(actions.debug_step_into, &QAction::triggered, this, [this] {
        emulation_command_queue.push(EmulationCommand::StepInto);
    });

    actions.debug_step_over = debug_menu->addAction(tr("Step &over"));
    actions.debug_step_over->setShortcut(QKeySequence(Qt::SHIFT | Qt::Key_F8));
    connect(actions.debug_step_over, &QAction::triggered, this, [this] {
        emulation_command_queue.push(EmulationCommand::StepOver);
    });

    actions.debug_step_out = debug_menu->addAction(tr("Step o&ut"));
    actions.debug_step_out->setShortcut(
        QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_F8));
    connect(actions.debug_step_out, &QAction::triggered, this, [this] {
        emulation_command_queue.push(EmulationCommand::StepOut);
    });

    debug_menu->addSeparator();

    actions.debug_jump_to_pc = debug_menu->addAction(tr("&Jump to PC"));
    connect(actions.debug_jump_to_pc, &QAction::triggered,
            debugger_window, &DebuggerWindow::jump_to_pc);

    actions.debug_go_to_address = debug_menu->addAction(tr("&Go to address…"));
    connect(actions.debug_go_to_address, &QAction::triggered,
            debugger_window, &DebuggerWindow::go_to_address);

    debug_menu->addSeparator();

    actions.debug_inline_assembler = debug_menu->addAction(
        tr("&Inline assembler…"));
    connect(actions.debug_inline_assembler, &QAction::triggered,
            this, [this] { debugger_window->show_inline_assembler(); });

    actions.debug_find_instruction = debug_menu->addAction(
        tr("Find o&p code…"));
    connect(actions.debug_find_instruction, &QAction::triggered,
            this, [this] { debugger_window->find_instruction(); });

    debug_menu->addSeparator();

    actions.debug_toggle_breakpoint = debug_menu->addAction(tr("&Toggle breakpoint"));
    actions.debug_toggle_breakpoint->setShortcut(QKeySequence(Qt::Key_F9));
    connect(actions.debug_toggle_breakpoint, &QAction::triggered,
            debugger_window, &DebuggerWindow::toggle_breakpoint);

    actions.debug_clear_breakpoints = debug_menu->addAction(tr("&Clear all breakpoints"));
    connect(actions.debug_clear_breakpoints, &QAction::triggered,
            debugger_window, &DebuggerWindow::clear_all_breakpoints);

    debug_menu->addSeparator();

    actions.debug_save_breakpoints = debug_menu->addAction(
        tr("Sa&ve breakpoints…"));
    connect(actions.debug_save_breakpoints, &QAction::triggered,
            this, &MainWindow::save_breakpoints_dialog);

    actions.debug_load_breakpoints = debug_menu->addAction(
        tr("Loa&d breakpoints…"));
    connect(actions.debug_load_breakpoints, &QAction::triggered,
            this, &MainWindow::load_breakpoints_dialog);
    debugger_window->set_debug_menu(debug_menu);

    // **** EMULATION ****
    auto *emulation_menu = bar->addMenu(tr("Emulation"));

    actions.emulation_go = emulation_menu->addAction(tr("&Go"));
    actions.emulation_go->setShortcut(QKeySequence(Qt::Key_F5));
    connect(actions.emulation_go, &QAction::triggered, this, [this] {
        emulation_command_queue.push(EmulationCommand::Run);
    });

    actions.emulation_break = emulation_menu->addAction(tr("&Break"));
    actions.emulation_break->setShortcut(QKeySequence(Qt::Key_F6));
    connect(actions.emulation_break, &QAction::triggered, this, [this] {
        emulation_command_queue.push(EmulationCommand::Pause);
    });

    emulation_menu->addSeparator();

    actions.reset = emulation_menu->addAction(tr("&Reset"));
    actions.reset->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_F12));
    connect(actions.reset, &QAction::triggered, this, [this] {
        reset_machine(selected_model);
    });

    emulation_menu->addSeparator();

    auto *model_menu = emulation_menu->addMenu(tr("&Model"));
    auto *model_group = new QActionGroup(model_menu);
    model_group->setExclusive(true);
    const std::array<QString, StandardCpcModels.size()> model_names{
        tr("CPC &464 (64 KB)"), tr("CPC &664 (64 KB)"), tr("CPC 6&128 (128 KB)")
    };
    for (size_t index = 0; index < StandardCpcModels.size(); ++index) {
        const ModelType model = StandardCpcModels[index];
        QAction *action = model_menu->addAction(model_names[index]);
        action->setCheckable(true);
        action->setStatusTip(tr("Switch to this model and reset the emulated computer."));
        model_group->addAction(action);
        actions.machine_models[index] = action;
        connect(action, &QAction::triggered, this, [this, model] {
            if (model != matching_cpc_model(active_machine.roms, emulation_ui_state.memory_size)) {
                reset_machine(model);
            }
        });
    }

    auto *brand_menu = emulation_menu->addMenu(
        tr("Computer brand on s&tartup"));
    auto *brand_group = new QActionGroup(this);
    brand_group->setExclusive(true);
    const std::array<QString, 8> brand_names{
        tr("&ISP"), tr("&Triumph"), tr("&Saisho"), tr("S&olavox"),
        tr("&AWA"), tr("Sch&neider"), tr("O&rion"), tr("A&mstrad")
    };
    for (size_t index = 0; index < actions.computer_brands.size(); ++index) {
        QAction *action = brand_menu->addAction(brand_names[index]);
        action->setCheckable(true);
        brand_group->addAction(action);
        actions.computer_brands[index] = action;
        connect(action, &QAction::triggered, this, [this, index] {
            const auto brand = static_cast<ComputerBrand>(index);
            settings.set_computer_brand(brand);
            emulation_command_queue.push<CommandParameterComputerBrand>(
                EmulationCommand::SetComputerBrand, brand);
        });
    }

    auto *memory_menu = emulation_menu->addMenu(tr("&Memory..."));
    auto *memory_group = new QActionGroup(this);
    memory_group->setExclusive(true);
    const std::array<QString, 3> memory_names{
        tr("&64k"), tr("&128k"), tr("&512k+64k=576k")
    };
    const std::array<MemorySize, 3> memory_sizes{
        MemorySize::K64, MemorySize::K128, MemorySize::K576
    };
    for (size_t index = 0; index < actions.memory_sizes.size(); ++index) {
        QAction *action = memory_menu->addAction(memory_names[index]);
        action->setCheckable(true);
        memory_group->addAction(action);
        actions.memory_sizes[index] = action;
        connect(action, &QAction::triggered, this, [this, index, memory_sizes] {
            const MemorySize size = memory_sizes[index];
            if (size == active_machine.memory && size == emulation_ui_state.memory_size) return;
            auto configuration = active_machine;
            configuration.memory = size;
            edit_machine_configuration(std::move(configuration));
        });
    }

    auto *crtc_menu = emulation_menu->addMenu(tr("&CRTC..."));
    auto *crtc_group = new QActionGroup(crtc_menu);
    crtc_group->setExclusive(true);
    const std::array<std::pair<CRTC::Type, QString>, 3> crtc_types{{
        {CRTC::TypeUM6845, tr("Type &0 (UM6845)")},
        {CRTC::TypeUM684R, tr("Type &1 (UM6845R)")},
        {CRTC::TypeMC6845, tr("Type &2 (MC6845)")}
    }};
    for (const auto& [type, label] : crtc_types) {
        QAction *action = crtc_menu->addAction(label);
        action->setCheckable(true);
        action->setChecked(type == selected_crtc_type);
        action->setStatusTip(tr("Apply this CRTC type on reset or restart."));
        crtc_group->addAction(action);
        connect(action, &QAction::triggered, this, [this, type] {
            selected_crtc_type = type;
            settings.set_crtc_type(type);
        });
    }

    // ->  **** MONITOR ****
    auto *monitor_menu = emulation_menu->addMenu(tr("Mo&nitor"));
    auto *monitor_group = new QActionGroup(this);
    monitor_group->setExclusive(true);
    actions.mon_ctm_colour = monitor_menu->addAction(tr("&Colour monitor (CTM)"));
    actions.mon_ctm_colour->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_F9));
    actions.mon_green = monitor_menu->addAction(tr("&Green monitor (GT)"));
    actions.mon_green->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_F10));
    monitor_menu->addSeparator();
    actions.mon_grayscale = monitor_menu->addAction(tr("G&reyscale monitor"));
    actions.mon_amber = monitor_menu->addAction(tr("&Amber monitor"));

    actions.mon_ctm_colour->setCheckable(true);
    actions.mon_green->setCheckable(true);
    actions.mon_grayscale->setCheckable(true);
    actions.mon_amber->setCheckable(true);

    monitor_group->addAction(actions.mon_ctm_colour);
    monitor_group->addAction(actions.mon_green);
    monitor_group->addAction(actions.mon_grayscale);
    monitor_group->addAction(actions.mon_amber);

    actions.monitor_settings = emulation_menu->addAction(tr("Monitor &settings..."));
    connect(actions.monitor_settings, &QAction::triggered,
            this, &MainWindow::open_monitor_settings);

    const auto select_monitor = [this](MonitorType type) {
        settings.set_monitor_type(type);
        emulation_command_queue.push<CommandParameterMonitorType>(
            EmulationCommand::SetMonitorType, type);
    };
    connect(actions.mon_green, &QAction::triggered, this,
            [select_monitor] { select_monitor(MonitorType::Green); });
    connect(actions.mon_grayscale, &QAction::triggered, this,
            [select_monitor] { select_monitor(MonitorType::Grayscale); });
    connect(actions.mon_amber, &QAction::triggered, this,
            [select_monitor] { select_monitor(MonitorType::Amber); });
    connect(actions.mon_ctm_colour, &QAction::triggered, this,
            [select_monitor] { select_monitor(MonitorType::CtmColour); });

    emulation_menu->addSeparator();

    auto *input_menu = emulation_menu->addMenu(tr("&Input..."));
    actions.map_keyboard = input_menu->addAction(tr("Map &keyboard..."));
    connect(actions.map_keyboard, &QAction::triggered,
            this, &MainWindow::open_keyboard_mapping);
    actions.configure_joystick = input_menu->addAction(
        tr("Configure &joystick..."));
    connect(actions.configure_joystick, &QAction::triggered,
            this, &MainWindow::open_joystick_configuration);

    auto *printer_menu = emulation_menu->addMenu(tr("&Printer settings..."));
    actions.printer_file = printer_menu->addAction(
        tr("&Select/open printer output file..."));
    connect(actions.printer_file, &QAction::triggered,
            this, &MainWindow::open_printer_output_dialog);

    actions.printer_flush = printer_menu->addAction(
        tr("&Flush printer output file"));
    actions.printer_flush->setEnabled(false);
    connect(actions.printer_flush, &QAction::triggered, this, [this] {
        emulation_command_queue.push(EmulationCommand::FlushPrinterFile);
    });

    actions.printer_close = printer_menu->addAction(
        tr("&Close printer output file"));
    actions.printer_close->setEnabled(false);
    connect(actions.printer_close, &QAction::triggered, this, [this] {
        emulation_command_queue.push(EmulationCommand::ClosePrinterFile);
    });

    printer_menu->addSeparator();

    actions.printer_online = printer_menu->addAction(tr("Printer is &online"));
    actions.printer_online->setCheckable(true);
    actions.printer_online->setEnabled(false);
    connect(actions.printer_online, &QAction::triggered, this,
            [this](bool online) {
                emulation_command_queue.push<CommandParameterPrinterOnline>(
                    EmulationCommand::SetPrinterOnline, online);
            });

    printer_menu->addSeparator();
    auto *digiblaster = printer_menu->addAction(tr("&DigiBlaster (Centronics DAC)"));
    digiblaster->setCheckable(true);
    digiblaster->setChecked(settings.digiblaster_enabled());
    connect(digiblaster, &QAction::toggled, this, [this](bool enabled) {
        settings.set_digiblaster_enabled(enabled);
        emulation_command_queue.push<CommandParameterDigiBlaster>(
            EmulationCommand::SetDigiBlaster, enabled);
    });

    auto *fullscreen_menu = emulation_menu->addMenu(tr("F&ullscreen..."));
    actions.toggle_fullscreen = fullscreen_menu->addAction(
        tr("T&oggle fullscreen"));
    actions.toggle_fullscreen->setShortcut(
        QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_F12));
    actions.toggle_fullscreen->setCheckable(true);
    connect(actions.toggle_fullscreen, &QAction::triggered,
            this, [this](bool enabled) {
                set_fullscreen(enabled, fullscreen_fit_to_screen);
            });

    auto *fit_to_screen = fullscreen_menu->addAction(tr("&Fit to screen"));
    fit_to_screen->setCheckable(true);
    fit_to_screen->setChecked(fullscreen_fit_to_screen);
    connect(fit_to_screen, &QAction::toggled, this, [this](bool enabled) {
        set_fullscreen(fullscreen, enabled);
    });

    fullscreen_menu->addSeparator();

    actions.hide_menu_bar_in_fullscreen = fullscreen_menu->addAction(
        tr("Hide &menu bar (in fullscreen mode only)"));
    actions.hide_menu_bar_in_fullscreen->setShortcut(
        QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_F1));
    actions.hide_menu_bar_in_fullscreen->setCheckable(true);
    connect(actions.hide_menu_bar_in_fullscreen, &QAction::toggled,
            this, [this](bool enabled) {
                settings.set_hide_menu_bar_in_fullscreen(enabled);
                apply_fullscreen_chrome();
            });

    actions.hide_status_bar_in_fullscreen = fullscreen_menu->addAction(
        tr("Hide &status bar (in fullscreen mode only)"));
    actions.hide_status_bar_in_fullscreen->setShortcut(
        QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_F2));
    actions.hide_status_bar_in_fullscreen->setCheckable(true);
    connect(actions.hide_status_bar_in_fullscreen, &QAction::toggled,
            this, [this](bool enabled) {
                settings.set_hide_status_bar_in_fullscreen(enabled);
                apply_fullscreen_chrome();
            });

    auto *misc_menu = emulation_menu->addMenu(tr("Misc &options..."));
    actions.emulation_speed = misc_menu->addAction(tr("&Emulation speed..."));
    connect(actions.emulation_speed, &QAction::triggered,
            this, &MainWindow::open_emulation_speed_settings);

    actions.insane_mode = misc_menu->addAction(tr("&Insane mode"));
    actions.insane_mode->setShortcut(
        QKeySequence(Qt::SHIFT | Qt::CTRL | Qt::Key_F4));
    actions.insane_mode->setCheckable(true);
    connect(actions.insane_mode, &QAction::triggered,
            this, [this](bool enabled) {
                EmulationSpeedSettings speed_settings =
                    emulation_ui_state.emulation_speed_settings;
                speed_settings.insane_mode = enabled;
                settings.set_emulation_speed_settings(speed_settings);
                emulation_command_queue.push<CommandParameterEmulationSpeed>(
                    EmulationCommand::SetEmulationSpeed, speed_settings);
            });

    misc_menu->addSeparator();

    actions.resizable_window = misc_menu->addAction(tr("&Resizable window"));
    actions.resizable_window->setCheckable(true);
    actions.resizable_window->setChecked(settings.resizable_window());
    connect(actions.resizable_window, &QAction::toggled, this, [this](bool enabled) {
        settings.set_resizable_window(enabled);
        if (!fullscreen) {
            apply_window_size_constraints();
            update_display_geometry();
        }
    });

    actions.hide_mouse_pointer = misc_menu->addAction(
        tr("&Hide mouse pointer"));
    actions.hide_mouse_pointer->setCheckable(true);
    connect(actions.hide_mouse_pointer, &QAction::toggled,
            this, [this](bool hidden) {
                settings.set_hide_mouse_pointer(hidden);
                if (hidden) {
                    display_window->setCursor(QCursor(Qt::BlankCursor));
                } else {
                    display_window->unsetCursor();
                }
            });

    emulation_menu->addSeparator();

    actions.roms = emulation_menu->addAction(tr("ROM&s..."));
    actions.roms->setShortcut(QKeySequence(Qt::Key_F12));
    connect(actions.roms, &QAction::triggered,
            this, &MainWindow::open_rom_settings);

    // **** HELP ****
    auto *help_menu = bar->addMenu(tr("Help"));
    auto *about_anycpc = help_menu->addAction(tr("&About AnyCPC..."));
    connect(about_anycpc, &QAction::triggered, this, [this] {
        QMessageBox::about(
            this, tr("About AnyCPC"),
            tr("<h2>AnyCPC<br><span style=\"font-size: 9pt; font-weight: normal;\">%1</span></h2>"
               "<p><b>Amstrad CPC emulator</b></p>"
               "<p>&copy; 1998&ndash;2026 by Philippe Widmer a.k.a Flynn</p>"
               "<p><nobr>vbCPC &rarr; WinCPC &rarr; MacCPC &rarr; CPC++ &rarr; AnyCPC</nobr></p>"
               "<p>Powered by:<br>"
               "<nobr>Qt, OpenGL, OpenAL, SDL and zlib.</nobr></p>")
                .arg(QCoreApplication::applicationVersion()));
    });

    // Keep menu shortcuts active when fullscreen hides the menu bar.
    const auto menu_actions = bar->findChildren<QAction *>();
    for (QAction *action : menu_actions) {
        if (!action->shortcut().isEmpty()) addAction(action);
    }
}

void MainWindow::create_status_bar()
{
    QStatusBar *bar = statusBar();
    bar->setSizeGripEnabled(false);
    bar->setMinimumHeight(25);
    bar->showMessage(tr("Welcome to AnyCPC Amstrad Emulator"));

    const auto add_separator = [bar] {
        auto *separator = new QFrame(bar);
        separator->setFrameShape(QFrame::VLine);
        separator->setFrameShadow(QFrame::Sunken);
        bar->addPermanentWidget(separator);
        return separator;
    };
    const auto add_button = [bar](
            QAction *action,
            Qt::ToolButtonStyle button_style = Qt::ToolButtonIconOnly) {
        auto *button = new QToolButton(bar);
        button->setDefaultAction(action);
        button->setAutoRaise(true);
        button->setToolButtonStyle(button_style);
        button->setFixedHeight(22);
        bar->addPermanentWidget(button);
        return button;
    };

    actions.monitor_settings->setIcon(
        QIcon(QStringLiteral(":/data/icons/monitor.svg")));
    QToolButton *monitor = add_button(actions.monitor_settings);
    monitor->setFixedWidth(24);
    monitor->setIconSize(QSize(18, 18));

    add_separator();

    actions.insert_disc_a->setIcon(
        QIcon(QStringLiteral(":/data/icons/disk_a.svg")));
    actions.insert_disc_b->setIcon(
        QIcon(QStringLiteral(":/data/icons/disk_b.svg")));
    QToolButton *drive_a = add_button(actions.insert_disc_a);
    drive_a->setFixedWidth(24);
    drive_a->setIconSize(QSize(18, 18));
    drive_a->setToolTip(tr("Insert disc into drive A"));
    QToolButton *drive_b = add_button(actions.insert_disc_b);
    drive_b->setFixedWidth(24);
    drive_b->setIconSize(QSize(18, 18));
    drive_b->setToolTip(tr("Insert disc into drive B"));

    add_separator();

    actions.tape_play->setIcon(
        style()->standardIcon(QStyle::SP_MediaPlay));
    actions.tape_rewind->setIcon(
        style()->standardIcon(QStyle::SP_MediaSeekBackward));
    actions.tape_stop->setIcon(
        style()->standardIcon(QStyle::SP_MediaStop));
    actions.tape_eject->setIcon(QIcon::fromTheme(
        QStringLiteral("media-eject"),
        style()->standardIcon(QStyle::SP_ArrowUp)));
    add_button(actions.tape_play);
    add_button(actions.tape_rewind);
    add_button(actions.tape_stop);
    add_button(actions.tape_eject);

    add_separator();

    auto *drive_status = new QWidget(bar);
    auto *drive_layout = new QHBoxLayout(drive_status);
    drive_layout->setContentsMargins(4, 0, 4, 0);
    drive_layout->setSpacing(4);
    for (int drive = 0; drive < 2; ++drive) {
        auto *name = new QLabel(
            drive == 0 ? QStringLiteral("A:") : QStringLiteral("B:"),
            drive_status);
        drive_layout->addWidget(name);
        auto *led = new QLabel(drive_status);
        led->setFixedSize(15, 6);
        led->setToolTip(drive == 0 ? tr("Drive A activity")
                                   : tr("Drive B activity"));
        drive_activity_leds[drive] = led;
        drive_layout->addWidget(led);
    }
    bar->addPermanentWidget(drive_status);

    add_separator();

    keyboard_layer_status = new QLabel(tr("Layer 99"), bar);
    keyboard_layer_status->setAlignment(Qt::AlignCenter);
    keyboard_layer_status->setFixedWidth(
        keyboard_layer_status->sizeHint().width());
    bar->addPermanentWidget(keyboard_layer_status);

    add_separator();

    {
        gdb_status = new QLabel(tr("GDB connected"), bar);
        gdb_status->setAlignment(Qt::AlignCenter);
        gdb_status->setContentsMargins(4, 0, 4, 0);
        const int connected_width = gdb_status->sizeHint().width();
        gdb_status->setText(tr("GDB listening"));
        gdb_status->setFixedWidth(std::max(connected_width, gdb_status->sizeHint().width()));
        bar->addPermanentWidget(gdb_status);
        gdb_status_separator = add_separator();
    }
    update_gdb_server_actions();

    emulation_speed_status = new QLabel(tr("INSANE 99999fps"), bar);
    emulation_speed_status->setAlignment(Qt::AlignCenter);
    emulation_speed_status->setContentsMargins(4, 0, 10, 0);
    emulation_speed_status->setFixedWidth(
        emulation_speed_status->sizeHint().width());
    bar->addPermanentWidget(emulation_speed_status);

    apply_runtime_status({});
}

void MainWindow::apply_runtime_status(
    const EmulationRuntimeStatus& status)
{
    for (int drive = 0; drive < 2; ++drive) {
        drive_activity_leds[drive]->setStyleSheet(
            status.drive_active[drive]
                ? QStringLiteral("background-color: #ff2020;")
                : QStringLiteral("background-color: #600000;"));
    }
    keyboard_layer_status->setText(
        tr("Layer %1").arg(status.keyboard_layer + 1));
    if (status.insane_mode) {
        emulation_speed_status->setText(
            tr("INSANE %1fps").arg(status.fps));
    } else {
        emulation_speed_status->setText(
            tr("%1% %2fps")
                .arg(status.emulation_speed_percent)
                .arg(status.fps));
    }
}

void MainWindow::apply_emulation_ui_state(const EmulationUiState& state) {
    const bool debugger_opening =
        emulation_ui_state.execution_mode == CPC::ExecutionMode::Running &&
        state.execution_mode == CPC::ExecutionMode::Paused;
    const bool ownership_changed = state.gdb_attached != emulation_ui_state.gdb_attached;
    const bool memory_changed = emulation_ui_state.memory_size != state.memory_size;
    const bool aspect_changed = gt_reference_aspect_enabled(emulation_ui_state) != gt_reference_aspect_enabled(state);
    emulation_ui_state = state;
    if (aspect_changed) {
        if (!fullscreen && !actions.resizable_window->isChecked()) apply_window_size_constraints();
        update_display_geometry();
    }
    display_renderer->set_unthrottled(state.emulation_speed_settings.insane_mode);
    if (ownership_changed) {
        if (gdb_server) {
            gdb_status->setText(state.gdb_attached ? tr("GDB connected") : tr("GDB listening"));
            gdb_status->setStyleSheet(state.gdb_attached ? QStringLiteral("color: #008000;")
                                                        : QStringLiteral("color: #767676;"));
        }
        machine_configuration_pending = false;
        update_machine_actions();
    } else if (memory_changed) {
        update_model_actions();
    }
    const bool paused = state.execution_mode == CPC::ExecutionMode::Paused;
    const bool local_control = paused && !state.gdb_attached;
    {
        const DebuggerDisassemblySettings& debugger_settings =
            state.debugger_disassembly_settings;
        const QSignalBlocker z80_blocker(actions.debug_disassemble_z80);
        const QSignalBlocker intel_blocker(actions.debug_disassemble_8080);
        const QSignalBlocker capital_blocker(actions.debug_disassembly_capital);
        const QSignalBlocker db_blocker(actions.debug_disassembly_use_db);
        actions.debug_disassemble_z80->setChecked(
            debugger_settings.platform ==
            DebuggerDisassemblyPlatform::ZilogZ80);
        actions.debug_disassemble_8080->setChecked(
            debugger_settings.platform ==
            DebuggerDisassemblyPlatform::Intel8080);
        actions.debug_disassembly_capital->setChecked(
            debugger_settings.capital);
        actions.debug_disassembly_use_db->setChecked(debugger_settings.use_db);
    }
    actions.emulation_go->setEnabled(local_control);
    actions.load_snapshot->setEnabled(!state.gdb_attached);
    actions.load_binary->setEnabled(!state.gdb_attached);
    actions.emulation_break->setEnabled(!paused);
    actions.debug_step_into->setEnabled(local_control);
    actions.debug_step_over->setEnabled(local_control);
    actions.debug_step_out->setEnabled(local_control);
    actions.debug_jump_to_pc->setEnabled(paused);
    actions.debug_go_to_address->setEnabled(paused);
    actions.debug_inline_assembler->setEnabled(local_control);
    actions.debug_find_instruction->setEnabled(paused);
    actions.debug_toggle_breakpoint->setEnabled(local_control);
    actions.debug_clear_breakpoints->setEnabled(local_control);
    actions.debug_save_breakpoints->setEnabled(paused);
    actions.debug_load_breakpoints->setEnabled(local_control);
    actions.remove_disc_a->setEnabled(state.disk_a_inserted);
    actions.remove_disc_b->setEnabled(state.disk_b_inserted);
    const std::array<bool, 2> disk_inserted{
        state.disk_a_inserted, state.disk_b_inserted
    };
    const std::array<QAction *, 2> write_protected_actions{
        actions.write_protected_disc_a, actions.write_protected_disc_b
    };
    for (int drive = 0; drive < 2; ++drive) {
        QAction *action = write_protected_actions[drive];
        const QSignalBlocker blocker(action);
        action->setEnabled(disk_inserted[drive] && !archive_disk_inserted[drive]);
        action->setChecked(state.disk_write_protected[drive]);
    }
    actions.mon_ctm_colour->setChecked(state.monitor_type == MonitorType::CtmColour);
    actions.mon_green->setChecked(state.monitor_type == MonitorType::Green);
    actions.mon_grayscale->setChecked(state.monitor_type == MonitorType::Grayscale);
    actions.mon_amber->setChecked(state.monitor_type == MonitorType::Amber);
    const size_t selected_brand = static_cast<size_t>(state.computer_brand);
    for (size_t index = 0; index < actions.computer_brands.size(); ++index) {
        const QSignalBlocker blocker(actions.computer_brands[index]);
        actions.computer_brands[index]->setChecked(index == selected_brand);
    }
    size_t selected_memory = 1;
    switch (state.memory_size) {
        case MemorySize::K64: selected_memory = 0; break;
        case MemorySize::K128: selected_memory = 1; break;
        case MemorySize::K576: selected_memory = 2; break;
    }
    for (size_t index = 0; index < actions.memory_sizes.size(); ++index) {
        const QSignalBlocker blocker(actions.memory_sizes[index]);
        actions.memory_sizes[index]->setChecked(index == selected_memory);
    }
    {
        const QSignalBlocker blocker(actions.insane_mode);
        actions.insane_mode->setChecked(
            state.emulation_speed_settings.insane_mode);
    }
    actions.tape_eject->setEnabled(state.tape_inserted);
    actions.tape_play->setEnabled(state.tape_inserted & !state.tape_play_pressed);
    actions.tape_stop->setEnabled(state.tape_inserted & state.tape_play_pressed);
    actions.tape_rewind->setEnabled(state.tape_inserted);
    const bool printer_file_open = !state.printer_filename.empty();
    actions.printer_flush->setEnabled(printer_file_open);
    actions.printer_close->setEnabled(printer_file_open);
    actions.printer_online->setEnabled(printer_file_open);
    {
        const QSignalBlocker blocker(actions.printer_online);
        actions.printer_online->setChecked(
            printer_file_open && state.printer_online);
    }
    const QString printer_filename =
        QString::fromUtf8(state.printer_filename.c_str());
    if (settings.printer_output_file() != printer_filename) {
        settings.set_printer_output_file(printer_filename);
    }
    if (settings.printer_online() != state.printer_online) {
        settings.set_printer_online(state.printer_online);
    }
    if (debugger_opening) {
        release_all_keys();
    }
    debugger_window->apply_emulation_ui_state(state);
}

void MainWindow::open_disc_dialog(int drive) {
    release_all_keys();
    const QString filename = QFileDialog::getOpenFileName(
        this, tr("Insert disc"), settings.disk_directory(drive),
        tr("CPC disc images (*.dsk *.DSK *.zip *.ZIP);;All files (*)"));
    if (filename.isEmpty()) return;
    settings.set_disk_directory(drive, QFileInfo(filename).absolutePath());

    if (QFileInfo(filename).suffix().compare(QStringLiteral("zip"), Qt::CaseInsensitive) == 0) {
        auto member = select_archive_member(
            filename, {QStringLiteral("dsk")}, tr("Select disc image"));
        if (!member) return;

        const MediaSource source{
            filename.toUtf8().toStdString(), member->filename
        };
        emulation_command_queue.push<CommandParameterInsertDisk>(
            EmulationCommand::InsertDisk, drive, source, std::move(member->data));
        return;
    }

    emulation_command_queue.push<CommandParameterInsertDisk>(
        EmulationCommand::InsertDisk, drive,
        MediaSource{filename.toUtf8().toStdString(), {}},
        settings.disk_write_protected(drive));
}

void MainWindow::open_blank_disc_dialog(int drive) {
    release_all_keys();

    QDialog dialog(this);
    dialog.setWindowTitle(tr("Insert blank disc"));

    auto *format = new QComboBox(&dialog);
    format->addItem(tr("Single side, 40 tracks"),
                    static_cast<int>(BlankDiskGeometry::SingleSided40Tracks));
    format->addItem(tr("Double side, 40 tracks"),
                    static_cast<int>(BlankDiskGeometry::DoubleSided40Tracks));
    format->addItem(tr("Single side, 80 tracks"),
                    static_cast<int>(BlankDiskGeometry::SingleSided80Tracks));
    format->addItem(tr("Double side, 80 tracks"),
                    static_cast<int>(BlankDiskGeometry::DoubleSided80Tracks));

    auto *format_disk = new QCheckBox(tr("Format blank disc"), &dialog);
    format_disk->setChecked(false);

    auto *form = new QFormLayout;
    form->addRow(tr("Disc format"), format);
    form->addRow(QString(), format_disk);

    auto *buttons = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

    auto *layout = new QVBoxLayout(&dialog);
    layout->addLayout(form);
    layout->addWidget(buttons);
    layout->setSizeConstraint(QLayout::SetFixedSize);

    if (dialog.exec() != QDialog::Accepted) return;

    const QString initial = settings.disk_directory(drive);

    QString filename = QFileDialog::getSaveFileName(
        this, tr("Create blank disc"), initial,
        tr("CPC disc images (*.dsk *.DSK);;All files (*)"));
    if (filename.isEmpty()) return;
    if (QFileInfo(filename).suffix().isEmpty()) {
        filename += QStringLiteral(".dsk");
    }

    settings.set_disk_directory(drive, QFileInfo(filename).absolutePath());
    settings.set_disk_write_protected(drive, false);

    const auto geometry = static_cast<BlankDiskGeometry>(
        format->currentData().toInt());
    emulation_command_queue.push<CommandParameterInsertBlankDisk>(
        EmulationCommand::InsertBlankDisk, drive,
        filename.toUtf8().toStdString(), geometry, format_disk->isChecked());
}

void MainWindow::open_tape_dialog() {
    release_all_keys();
    const QString filename = QFileDialog::getOpenFileName(
        this, tr("Insert tape"), settings.tape_directory(),
        tr("CPC tape images (*.cdt *.CDT *.tzx *.TZX *.zip *.ZIP);;All files (*)"));
    if (filename.isEmpty()) return;
    settings.set_tape_directory(QFileInfo(filename).absolutePath());

    if (QFileInfo(filename).suffix().compare(QStringLiteral("zip"), Qt::CaseInsensitive) == 0) {
        auto member = select_archive_member(
            filename,
            {QStringLiteral("cdt"), QStringLiteral("tzx")},
            tr("Select tape image"));
        if (!member) return;

        const MediaSource source{
            filename.toUtf8().toStdString(), member->filename
        };
        emulation_command_queue.push<CommandParameterInsertTape>(
            EmulationCommand::InsertTape, source, std::move(member->data));
        return;
    }

    emulation_command_queue.push<CommandParameterInsertTape>(
        EmulationCommand::InsertTape,
        MediaSource{filename.toUtf8().toStdString(), {}});
}

void MainWindow::open_snapshot_dialog()
{
    release_all_keys();
    const QString filename = QFileDialog::getOpenFileName(
        this, tr("Load snapshot"), QString(),
        tr("CPC snapshots (*.sna *.SNA *.zip *.ZIP);;All files (*)"));
    if (filename.isEmpty()) return;

    std::vector<byte> data;
    if (QFileInfo(filename).suffix().compare(
            QStringLiteral("zip"), Qt::CaseInsensitive) == 0) {
        auto member = select_archive_member(
            filename, {QStringLiteral("sna")}, tr("Select snapshot"));
        if (!member) return;
        data = std::move(member->data);
    } else {
        QFile file(filename);
        if (!file.open(QIODevice::ReadOnly)) {
            QMessageBox::critical(this, tr("Cannot load snapshot"),
                                  file.errorString());
            return;
        }
        const QByteArray contents = file.readAll();
        data.assign(reinterpret_cast<const byte *>(contents.constData()),
                    reinterpret_cast<const byte *>(contents.constData()) +
                        contents.size());
    }

    emulation_command_queue.push<CommandParameterLoadSnapshot>(
        EmulationCommand::LoadSnapshot, std::move(data));
}

void MainWindow::save_snapshot_dialog(int memory_kb)
{
    release_all_keys();
    QString filename = QFileDialog::getSaveFileName(
        this, tr("Save %1 KB snapshot").arg(memory_kb), QString(),
        tr("CPC snapshot (*.sna);;All files (*)"));
    if (filename.isEmpty()) return;
    if (!filename.endsWith(QStringLiteral(".sna"), Qt::CaseInsensitive)) {
        filename += QStringLiteral(".sna");
    }

    emulation_command_queue.push<CommandParameterSaveSnapshot>(
        EmulationCommand::SaveSnapshot,
        filename.toUtf8().toStdString(), memory_kb);
}

void MainWindow::save_screenshot_dialog(bool raw)
{
    release_all_keys();
    QString filename = QFileDialog::getSaveFileName(
        this, raw ? tr("Save raw screenshot") : tr("Save screenshot"),
        QString(), tr("PNG images (*.png);;All files (*)"));
    if (filename.isEmpty()) return;
    if (!filename.endsWith(QStringLiteral(".png"), Qt::CaseInsensitive)) {
        filename += QStringLiteral(".png");
    }

    emulation_command_queue.push<CommandParameterSaveScreenshot>(
        raw ? EmulationCommand::SaveRawScreenshot
            : EmulationCommand::SaveScreenshot,
        filename.toUtf8().toStdString());
}

void MainWindow::save_breakpoints_dialog()
{
    release_all_keys();
    QString filename = QFileDialog::getSaveFileName(
        this, tr("Save breakpoints"), settings.breakpoint_directory(),
        tr("WinCPC breakpoint files (*.brk *.BRK);;All files (*)"));
    if (filename.isEmpty()) return;
    if (!filename.endsWith(QStringLiteral(".brk"), Qt::CaseInsensitive)) {
        filename += QStringLiteral(".brk");
    }

    settings.set_breakpoint_directory(QFileInfo(filename).absolutePath());
    emulation_command_queue.push<CommandParameterDebuggerBreakpointFile>(
        EmulationCommand::DebuggerSaveBreakpoints,
        filename.toUtf8().toStdString());
}

void MainWindow::load_breakpoints_dialog()
{
    release_all_keys();
    const QString filename = QFileDialog::getOpenFileName(
        this, tr("Load breakpoints"), settings.breakpoint_directory(),
        tr("WinCPC breakpoint files (*.brk *.BRK);;All files (*)"));
    if (filename.isEmpty()) return;

    settings.set_breakpoint_directory(QFileInfo(filename).absolutePath());
    emulation_command_queue.push<CommandParameterDebuggerBreakpointFile>(
        EmulationCommand::DebuggerLoadBreakpoints,
        filename.toUtf8().toStdString());
}

void MainWindow::open_binary_dialog()
{
    release_all_keys();
    const QString filename = QFileDialog::getOpenFileName(
        this, tr("Load binary"), settings.binary_directory(),
        tr("Binary files (*.bin *.BIN *.zip *.ZIP);;All files (*)"));
    if (filename.isEmpty()) return;

    std::vector<byte> data;
    if (QFileInfo(filename).suffix().compare(
            QStringLiteral("zip"), Qt::CaseInsensitive) == 0) {
        auto member = select_archive_member(
            filename, {QStringLiteral("bin")}, tr("Select binary file"));
        if (!member) return;
        data = std::move(member->data);
    } else {
        QFile file(filename);
        if (!file.open(QIODevice::ReadOnly)) {
            QMessageBox::critical(this, tr("Cannot load binary"),
                                  file.errorString());
            return;
        }
        const QByteArray contents = file.readAll();
        data.assign(reinterpret_cast<const byte *>(contents.constData()),
                    reinterpret_cast<const byte *>(contents.constData()) +
                        contents.size());
    }

    QDialog dialog(this);
    dialog.setWindowTitle(tr("Load binary"));
    auto *layout = new QVBoxLayout(&dialog);
    auto *address_layout = new QHBoxLayout;
    address_layout->addWidget(new QLabel(tr("Load binary file at:"), &dialog));
    auto *address = new HexValueEdit(
        4, HexValueEdit::Access::Editable, &dialog);
    address->set_hex_value(settings.binary_load_address());
    address->setCursorPosition(0);
    address_layout->addWidget(address);
    layout->addLayout(address_layout);

    auto *buttons = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    auto *ok_button = buttons->button(QDialogButtonBox::Ok);
    connect(address, &QLineEdit::textChanged, &dialog,
            [address, ok_button] { ok_button->setEnabled(address->hasAcceptableInput()); });
    layout->addWidget(buttons);

    address->setFocus();
    if (dialog.exec() != QDialog::Accepted) return;

    bool valid = false;
    const unsigned int load_address = address->hex_value(&valid);
    if (!valid) return;
    if (data.size() > 0x10000u - load_address) {
        QMessageBox::critical(
            this, tr("Cannot load binary"),
            tr("The binary file does not fit between %1 and FFFF.")
                .arg(load_address, 4, 16, QLatin1Char('0')).toUpper());
        return;
    }

    settings.set_binary_directory(QFileInfo(filename).absolutePath());
    settings.set_binary_load_address(load_address);
    emulation_command_queue.push<CommandParameterLoadBinary>(
        EmulationCommand::LoadBinary, std::move(data),
        static_cast<word>(load_address));
}

void MainWindow::open_autotype_dialog()
{
    release_all_keys();

    if (!autotype_dialog) {
        autotype_dialog = new QDialog(this);
        autotype_dialog->setWindowTitle(tr("Autotype"));
        autotype_dialog->resize(560, 360);

        auto *layout = new QVBoxLayout(autotype_dialog);
        autotype_text_edit = new QPlainTextEdit(autotype_dialog);
        autotype_text_edit->setFont(
            QFontDatabase::systemFont(QFontDatabase::FixedFont));
        layout->addWidget(autotype_text_edit);

        auto *buttons = new QDialogButtonBox(
            QDialogButtonBox::Ok | QDialogButtonBox::Cancel,
            autotype_dialog);
        connect(buttons, &QDialogButtonBox::accepted,
                autotype_dialog, &QDialog::accept);
        connect(buttons, &QDialogButtonBox::rejected,
                autotype_dialog, &QDialog::reject);
        layout->addWidget(buttons);
    }

    autotype_text_edit->setFocus();
    const int result = autotype_dialog->exec();
    if (result != QDialog::Accepted) {
        return;
    }

    QByteArray text = autotype_text_edit->toPlainText().toLatin1();
    if (text.isEmpty()) {
        return;
    }

    for (char& character : text) {
        const unsigned char value = static_cast<unsigned char>(character);
        if (value == '\t') {
            character = ' ';
        } else if (value != '\n' && (value < 32 || value > 126)) {
            character = '?';
        }
    }

    emulation_command_queue.push<CommandParameterAutotype>(
        EmulationCommand::StartAutotype, text.toStdString());
}

void MainWindow::open_rom_settings()
{
    release_all_keys();
    RomSettingsDialog dialog(active_machine.roms, settings.rom_directory(),
                             this);
    const int result = dialog.exec();
    settings.set_rom_directory(dialog.last_directory());
    if (result == QDialog::Accepted) {
        auto sources = dialog.rom_sources();
        if (sources != active_machine.roms) {
            auto configuration = active_machine;
            configuration.roms = std::move(sources);
            configuration.memory = emulation_ui_state.memory_size;
            edit_machine_configuration(std::move(configuration));
        }
    }
}

void MainWindow::open_keyboard_mapping()
{
    release_all_keys();
    KeyboardMappingDialog dialog(settings.keyboard_configuration(), this);
    if (dialog.exec() != QDialog::Accepted) return;

    const KeyboardConfiguration configuration =
        dialog.keyboard_configuration();
    settings.set_keyboard_configuration(configuration);
    emulation_command_queue.push<CommandParameterKeyboardConfiguration>(
        EmulationCommand::SetKeyboardConfiguration, configuration);
}

void MainWindow::open_joystick_configuration()
{
    release_all_keys();
    emulation_command_queue.push(EmulationCommand::RefreshJoysticks);
    JoystickConfigurationDialog dialog(
        settings.joystick_configurations(), joystick_snapshot, this);
    joystick_configuration_dialog = &dialog;
    QTimer poll_timer;
    connect(&poll_timer, &QTimer::timeout, this, [this] {
        emulation_command_queue.push(EmulationCommand::PollJoysticks);
    });
    poll_timer.start(33);
    const int result = dialog.exec();
    joystick_configuration_dialog = nullptr;
    if (result != QDialog::Accepted) return;

    const JoystickConfigurations configurations =
        dialog.joystick_configurations();
    settings.set_joystick_configurations(configurations);
    emulation_command_queue.push<CommandParameterJoystickConfigurations>(
        EmulationCommand::SetJoystickConfigurations, configurations);
}

void MainWindow::open_monitor_settings()
{
    release_all_keys();
    const MonitorSettings original = emulation_ui_state.monitor_settings;
    const auto preview = [this](const MonitorSettings& monitor_settings) {
        emulation_command_queue.push<CommandParameterMonitorSettings>(
            EmulationCommand::SetMonitorSettings, monitor_settings);
    };

    MonitorSettingsDialog dialog(original, preview, this);
    if (dialog.exec() == QDialog::Accepted) {
        settings.set_monitor_settings(dialog.monitor_settings());
    } else {
        preview(original);
    }
}

void MainWindow::open_emulation_speed_settings()
{
    release_all_keys();
    const EmulationSpeedSettings original =
        emulation_ui_state.emulation_speed_settings;
    const auto preview = [this](const EmulationSpeedSettings& speed_settings) {
        emulation_command_queue.push<CommandParameterEmulationSpeed>(
            EmulationCommand::SetEmulationSpeed, speed_settings);
    };

    EmulationSpeedDialog dialog(original, preview, this);
    if (dialog.exec() != QDialog::Accepted) {
        preview(original);
        return;
    }

    settings.set_emulation_speed_settings(
        dialog.emulation_speed_settings());
}

void MainWindow::apply_debugger_disassembly_settings()
{
    DebuggerDisassemblySettings debugger_settings;
    debugger_settings.platform = actions.debug_disassemble_8080->isChecked()
        ? DebuggerDisassemblyPlatform::Intel8080
        : DebuggerDisassemblyPlatform::ZilogZ80;
    debugger_settings.capital = actions.debug_disassembly_capital->isChecked();
    debugger_settings.use_db = actions.debug_disassembly_use_db->isChecked();
    settings.set_debugger_disassembly_settings(debugger_settings);
    emulation_command_queue.push<CommandParameterDebuggerDisassemblySettings>(
        EmulationCommand::DebuggerSetDisassemblySettings, debugger_settings);
}

void MainWindow::open_printer_output_dialog()
{
    release_all_keys();

    QString filename = QFileDialog::getSaveFileName(
        this, tr("Specify printer output file"), settings.printer_directory(),
        tr("Printer output files (*.prn *.PRN);;All files (*)"), nullptr,
        QFileDialog::DontConfirmOverwrite);
    if (filename.isEmpty()) return;
    if (QFileInfo(filename).suffix().isEmpty()) {
        filename += QStringLiteral(".prn");
    }

    bool append = false;
    if (QFileInfo::exists(filename)) {
        QMessageBox question(QMessageBox::Question, tr("AnyCPC"),
            tr("File \"%1\" already exists.").arg(filename),
            QMessageBox::NoButton, this);
        QPushButton *append_button = question.addButton(
            tr("Append"), QMessageBox::AcceptRole);
        QPushButton *overwrite_button = question.addButton(
            tr("Overwrite"), QMessageBox::DestructiveRole);
        QPushButton *cancel_button = question.addButton(
            QMessageBox::Cancel);
        question.setDefaultButton(append_button);
        question.exec();
        if (question.clickedButton() == cancel_button) return;
        append = question.clickedButton() == append_button;
        if (question.clickedButton() != append_button &&
            question.clickedButton() != overwrite_button) return;
    }

    settings.set_printer_directory(QFileInfo(filename).absolutePath());
    emulation_command_queue.push<CommandParameterOpenPrinterFile>(
        EmulationCommand::OpenPrinterFile,
        filename.toUtf8().toStdString(), append);
}

void MainWindow::apply_window_size_constraints()
{
    if (actions.resizable_window->isChecked()) {
        ui->centralwidget->setMinimumSize(NativeDisplaySize);
        setMaximumSize(QWIDGETSIZE_MAX, QWIDGETSIZE_MAX);
        setMinimumSize(0, 0);
        layout()->activate();
    } else {
        if (isMaximized()) showNormal();
        const QSize display_size = gt_reference_aspect_enabled(emulation_ui_state)
            ? with_gt_reference_aspect(DefaultDisplaySize) : DefaultDisplaySize;
        ui->centralwidget->setMinimumSize(display_size);
        setFixedSize(minimumSizeHint());
    }
}

void MainWindow::set_fullscreen(bool enabled, bool fit_to_screen)
{
    const bool scaling_changed = fullscreen_fit_to_screen != fit_to_screen;
    if (scaling_changed) {
        fullscreen_fit_to_screen = fit_to_screen;
        settings.set_fullscreen_fit_to_screen(fit_to_screen);
    }

    if (fullscreen == enabled) {
        if (scaling_changed) update_display_geometry();
        return;
    }

    fullscreen = enabled;
    settings.set_fullscreen(enabled);
    {
        const QSignalBlocker blocker(actions.toggle_fullscreen);
        actions.toggle_fullscreen->setChecked(enabled);
    }

    if (enabled) {
        normal_window_size = normalGeometry().size();
        layout()->setSizeConstraint(QLayout::SetNoConstraint);
        ui->centralwidget->setMinimumSize(0, 0);
        setMinimumSize(0, 0);
        setMaximumSize(QWIDGETSIZE_MAX, QWIDGETSIZE_MAX);
        apply_fullscreen_chrome();
        setWindowState(windowState() | Qt::WindowFullScreen);
    } else {
        menuBar()->show();
        statusBar()->show();
        layout()->setSizeConstraint(QLayout::SetDefaultConstraint);
        setWindowState(windowState() & ~Qt::WindowFullScreen);
        apply_window_size_constraints();
        if (actions.resizable_window->isChecked() && !isMaximized() && normal_window_size.isValid()) {
            resize(normal_window_size);
        }
    }

    update_display_geometry();
    display_container->setFocus();
    display_window->requestActivate();
}

void MainWindow::apply_fullscreen_chrome()
{
    menuBar()->setVisible(
        !fullscreen || !actions.hide_menu_bar_in_fullscreen->isChecked());
    statusBar()->setVisible(
        !fullscreen || !actions.hide_status_bar_in_fullscreen->isChecked());
}

void MainWindow::update_display_geometry()
{
    const QRect available = ui->centralwidget->contentsRect();
    if (available.isEmpty()) return;

    const int zoom = std::min(
        available.width() / NativeDisplaySize.width(),
        available.height() / NativeDisplaySize.height());
    const bool narrow_gt = gt_reference_aspect_enabled(emulation_ui_state);
    const QSize fit_size = !fullscreen && narrow_gt ? with_gt_reference_aspect(DefaultDisplaySize) : NativeDisplaySize;
    QSize display_size = fullscreen && !fullscreen_fit_to_screen && zoom >= 1
        ? NativeDisplaySize * zoom
        : fit_size.scaled(available.size(), Qt::KeepAspectRatio).expandedTo(QSize(1, 1));
    if (fullscreen && narrow_gt) display_size = with_gt_reference_aspect(display_size);
    display_container->setGeometry(
        QRect(available.x() + (available.width() - display_size.width()) / 2,
              available.y() + (available.height() - display_size.height()) / 2,
              display_size.width(), display_size.height()));
}

void MainWindow::restore_configuration()
{
    emulation_command_queue.push<CommandParameterKeyboardConfiguration>(
        EmulationCommand::SetKeyboardConfiguration,
        settings.keyboard_configuration());
    emulation_command_queue.push<CommandParameterJoystickConfigurations>(
        EmulationCommand::SetJoystickConfigurations,
        settings.joystick_configurations());
    emulation_command_queue.push<CommandParameterDigiBlaster>(
        EmulationCommand::SetDigiBlaster, settings.digiblaster_enabled());
    const QString printer_filename = settings.printer_output_file();
    if (!printer_filename.isEmpty()) {
        emulation_command_queue.push<CommandParameterOpenPrinterFile>(
            EmulationCommand::OpenPrinterFile,
            printer_filename.toUtf8().toStdString(), true);
        emulation_command_queue.push<CommandParameterPrinterOnline>(
            EmulationCommand::SetPrinterOnline, settings.printer_online());
    }
    for (int drive = 0; drive < 2; ++drive) {
        const MediaSource source = settings.disk_source(drive);
        if (!source.is_empty() && !insert_disk_source(drive, source)) {
            settings.set_disk_source(drive, {});
        }
    }

    const MediaSource tape = settings.tape_source();
    if (!tape.is_empty() && !insert_tape_source(tape)) {
        settings.set_tape_source({});
    }

    emulation_command_queue.push<CommandParameterComputerBrand>(
        EmulationCommand::SetComputerBrand, settings.computer_brand());
    emulation_command_queue.push<CommandParameterMonitorSettings>(
        EmulationCommand::SetMonitorSettings, settings.monitor_settings());
    emulation_command_queue.push<CommandParameterMonitorType>(
        EmulationCommand::SetMonitorType, settings.monitor_type());
    emulation_command_queue.push<CommandParameterEmulationSpeed>(
        EmulationCommand::SetEmulationSpeed,
        settings.emulation_speed_settings());
    emulation_command_queue.push<CommandParameterDebuggerDisassemblySettings>(
        EmulationCommand::DebuggerSetDisassemblySettings,
        settings.debugger_disassembly_settings());
}

void MainWindow::reset_machine(ModelType model)
{
    auto configuration = settings.machine_configuration(model);
    machine_configuration_pending = true;
    update_machine_actions();
    emulation_command_queue.push<CommandParameterReset>(
        EmulationCommand::Reset, selected_crtc_type, std::move(configuration));
}

void MainWindow::edit_machine_configuration(MachineConfiguration configuration)
{
    configuration.model = ModelType::Custom;
    machine_configuration_pending = true;
    update_machine_actions();
    emulation_command_queue.push<CommandParameterMachineConfiguration>(
        EmulationCommand::SetMachineConfiguration, std::move(configuration), true);
}

void MainWindow::update_machine_actions()
{
    const bool available = !machine_configuration_pending && !emulation_ui_state.gdb_attached;
    actions.reset->setEnabled(available);
    actions.roms->setEnabled(available);
    for (QAction *action : actions.memory_sizes) {
        action->setEnabled(available);
    }
    for (QAction *action : actions.machine_models) {
        action->setEnabled(available);
    }
    update_model_actions();
}

void MainWindow::update_model_actions()
{
    const ModelType matching = matching_cpc_model(active_machine.roms, emulation_ui_state.memory_size);
    for (size_t index = 0; index < StandardCpcModels.size(); ++index) {
        actions.machine_models[index]->setChecked(StandardCpcModels[index] == matching);
    }
}

bool MainWindow::insert_disk_source(int drive, const MediaSource& source)
{
    if (source.is_empty()) return false;

    if (!source.is_archive_member()) {
        emulation_command_queue.push<CommandParameterInsertDisk>(
            EmulationCommand::InsertDisk, drive, source,
            settings.disk_write_protected(drive));
        return true;
    }

    auto member = extract_archive_member(
        QString::fromUtf8(source.filename.c_str()),
        QString::fromUtf8(source.archive_member.c_str()),
        tr("Restore disc image"));
    if (!member) return false;

    emulation_command_queue.push<CommandParameterInsertDisk>(
        EmulationCommand::InsertDisk, drive, source, std::move(member->data));
    return true;
}

bool MainWindow::insert_tape_source(const MediaSource& source)
{
    if (source.is_empty()) return false;

    if (!source.is_archive_member()) {
        emulation_command_queue.push<CommandParameterInsertTape>(
            EmulationCommand::InsertTape, source);
        return true;
    }

    auto member = extract_archive_member(
        QString::fromUtf8(source.filename.c_str()),
        QString::fromUtf8(source.archive_member.c_str()),
        tr("Restore tape image"));
    if (!member) return false;

    emulation_command_queue.push<CommandParameterInsertTape>(
        EmulationCommand::InsertTape, source, std::move(member->data));
    return true;
}

std::optional<ArchiveMember> MainWindow::select_archive_member(
    const QString& archive_filename,
    const QStringList& extensions,
    const QString& dialog_title)
{
    try {
        const QByteArray archive_path = archive_filename.toUtf8();
        ZipReader archive(archive_path.constData());

        std::vector<const ZipReader::File *> candidates;
        for (const ZipReader::File& file : archive.get_files()) {
            const QString member_name = QString::fromUtf8(file.filename.c_str());
            const QString suffix = QFileInfo(member_name).suffix();
            if (std::any_of(extensions.cbegin(), extensions.cend(),
                            [&suffix](const QString& extension) {
                                return suffix.compare(extension, Qt::CaseInsensitive) == 0;
                            })) {
                candidates.push_back(&file);
            }
        }

        if (candidates.empty()) {
            QMessageBox::warning(this, dialog_title,
                                 tr("The ZIP archive contains no supported image."));
            return std::nullopt;
        }

        size_t selected_index = 0;
        if (candidates.size() > 1) {
            QStringList choices;
            for (const ZipReader::File *file : candidates) {
                choices.append(tr("%1  (%2 KiB)")
                    .arg(QString::fromUtf8(file->filename.c_str()))
                    .arg(static_cast<qulonglong>((file->sz + 1023) / 1024)));
            }

            bool accepted = false;
            const QString choice = QInputDialog::getItem(
                this, dialog_title, tr("Image:"), choices, 0, false, &accepted);
            if (!accepted) return std::nullopt;
            selected_index = static_cast<size_t>(choices.indexOf(choice));
        }

        return extract_archive_member(
            archive_filename,
            QString::fromUtf8(candidates[selected_index]->filename.c_str()),
            dialog_title);
    } catch (const std::exception& e) {
        QMessageBox::critical(this, dialog_title, QString::fromUtf8(e.what()));
    } catch (...) {
        QMessageBox::critical(this, dialog_title,
                              tr("Unknown error while reading ZIP archive."));
    }

    return std::nullopt;
}

std::optional<ArchiveMember> MainWindow::extract_archive_member(
    const QString& archive_filename,
    const QString& member_filename,
    const QString& dialog_title)
{
    try {
        const QByteArray archive_path = archive_filename.toUtf8();
        ZipReader archive(archive_path.constData());
        const std::string member_name = member_filename.toUtf8().toStdString();
        const ZipReader::Files& files = archive.get_files();
        const auto member = std::find_if(
            files.cbegin(), files.cend(),
            [&member_name](const ZipReader::File& file) {
                return file.filename == member_name;
            });
        if (member == files.cend()) {
            throw ZipReaderException(
                "File " + member_name + " not found in package");
        }

        if (member->sz > MaximumArchiveMediaSize) {
            QMessageBox::warning(
                this, dialog_title,
                tr("The selected image is too large to extract into memory."));
            return std::nullopt;
        }

        DataReader& extracted = archive.extract(member->filename);
        std::vector<byte> data(extracted.get_size());
        extracted.reset();
        if (extracted.read(data.data(), data.size()) != data.size()) {
            throw ZipReaderException("Could not read the extracted image.");
        }

        return ArchiveMember{member->filename, std::move(data)};
    } catch (const std::exception& e) {
        QMessageBox::critical(this, dialog_title, QString::fromUtf8(e.what()));
    } catch (...) {
        QMessageBox::critical(this, dialog_title,
                              tr("Unknown error while reading ZIP archive."));
    }

    return std::nullopt;
}

void MainWindow::show_message_box(const MessageBoxRequest& request) {
    QMessageBox::Icon icon = QMessageBox::NoIcon;

    switch (request.icon) {
        case MessageBoxIcon::Information: icon = QMessageBox::Information; break;
        case MessageBoxIcon::Warning: icon = QMessageBox::Warning; break;
        case MessageBoxIcon::Critical: icon = QMessageBox::Critical; break;
    }

    release_all_keys();
    QMessageBox message_box(icon, QString::fromUtf8(request.title.c_str()), QString::fromUtf8(request.message.c_str()), QMessageBox::Ok, this);
    message_box.exec();
}

void MainWindow::release_all_keys() {
    emulation_command_queue.push(EmulationCommand::ReleaseAllKeys);
}
