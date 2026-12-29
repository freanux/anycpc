#include "EmulationThread.hpp"
#include "Resources.hpp"
#include "AnyCPC.hpp"

#include <QDebug>
#include <QElapsedTimer>

#include <cmath>
#include <utility>

#include <iostream>

EmulationThread::EmulationThread(CpcInputQueue& input_queue,
                                 CpcFrameExchange& frame_exchange,
                                 EmulationCommandQueue& emulation_command_queue,
                                 CRTC::Type crtc_type,
                                 QObject *parent)
    : QThread(parent)
    , input_queue(input_queue)
    , frame_exchange(frame_exchange)
    , emulation_command_queue(emulation_command_queue)
    , crtc_type(crtc_type)
{
    qRegisterMetaType<EmulationRuntimeStatus>();
    qRegisterMetaType<JoystickSnapshot>();
    qRegisterMetaType<MachineConfiguration>();
}

void EmulationThread::attach_gdb(uint64_t id)
{
    gdb_connection = std::make_shared<GdbRsp::Connection>(id, [this, id](GdbRsp::Event event) {
        emit gdb_event(id, std::move(event));
    });
    emulation_command_queue.push<CommandParameterGdbConnection>(EmulationCommand::GdbAttach, gdb_connection);
}

void EmulationThread::request_gdb(uint64_t id, GdbRsp::Request request)
{
    if (!gdb_connection || gdb_connection->id != id) return;
    emulation_command_queue.push<CommandParameterGdbRequest>(EmulationCommand::GdbRequest, gdb_connection,
                                                           std::move(request));
}

void EmulationThread::disconnect_gdb(uint64_t id)
{
    if (!gdb_connection || gdb_connection->id != id) return;
    gdb_connection->open.store(false);
    emulation_command_queue.push<CommandParameterGdbConnection>(EmulationCommand::GdbDisconnect,
                                                               std::move(gdb_connection));
}

void EmulationThread::run()
{
    try {
        Resources resources;

        AnyCPC cpc(
            resources, input_queue, frame_exchange, emulation_command_queue,
            [this]() { emit frame_ready(); },
            [this](const EmulationUiState& state) { emit ui_state_changed(state); },
            [this](const MessageBoxRequest& request) { emit message_box_requested(request); },
            [this](int drive, bool inserted, const MediaSource& source) {
                emit disk_changed(
                    drive, inserted,
                    QString::fromUtf8(source.filename.c_str()),
                    QString::fromUtf8(source.archive_member.c_str()));
            },
            [this](bool inserted, const MediaSource& source) {
                emit tape_changed(
                    inserted,
                    QString::fromUtf8(source.filename.c_str()),
                    QString::fromUtf8(source.archive_member.c_str()));
            },
            [this](bool applied, const MachineConfiguration& configuration, bool user_edit) {
                emit machine_configuration_changed(applied, configuration, user_edit);
            },
            [this](const JoystickSnapshot& snapshot) {
                emit joystick_state_changed(snapshot);
            },
            [this](const EmulationRuntimeStatus& status) {
                emit runtime_status_changed(status);
            }
        );
        cpc.set_crtc_type(crtc_type);
        const MonitorSettings defaults;
        cpc.set_scanline_intensity(defaults.scanline_intensity);
        cpc.set_cornersize(defaults.border_rounding);
        cpc.set_short_wave_distortion(defaults.short_wave_distortion);
        cpc.set_rgb_shift(defaults.rgb_shift);
        cpc.set_curvature(defaults.curvature);
        cpc.publish_ui_state();
        cpc.run();
    } catch (const std::exception& e) {
        qCritical() << e.what();
        emit message_box_requested({MessageBoxIcon::Critical, "Emulation error", e.what()});
    } catch (...) {
        qCritical() << "unknown error";
    }
}
