#ifndef EMULATIONTHREAD_HPP
#define EMULATIONTHREAD_HPP

#include <QThread>
#include <QMetaType>
#include <QString>

#include <atomic>

#include "EmulationCommands.hpp"
#include "CpcFrameExchange.hpp"
#include "CpcInputQueue.hpp"
#include "EmulationRuntimeStatus.hpp"
#include "EmulationUiState.hpp"
#include "MessageBoxRequest.hpp"

Q_DECLARE_METATYPE(GdbRsp::Event)
Q_DECLARE_METATYPE(EmulationUiState)
Q_DECLARE_METATYPE(EmulationRuntimeStatus)
Q_DECLARE_METATYPE(MessageBoxRequest)
Q_DECLARE_METATYPE(JoystickSnapshot)
Q_DECLARE_METATYPE(MachineConfiguration)

class EmulationThread final : public QThread
{
    Q_OBJECT

signals:
    void frame_ready();
    void gdb_event(uint64_t id, GdbRsp::Event event);
    void ui_state_changed(EmulationUiState state);
    void runtime_status_changed(EmulationRuntimeStatus status);
    void message_box_requested(MessageBoxRequest request);
    void disk_changed(int drive, bool inserted, QString filename,
                      QString archive_member);
    void tape_changed(bool inserted, QString filename, QString archive_member);
    void machine_configuration_changed(bool applied, MachineConfiguration configuration, bool user_edit);
    void joystick_state_changed(JoystickSnapshot snapshot);

public:
    explicit EmulationThread(CpcInputQueue& input_queue,
                             CpcFrameExchange& frame_exchange,
                             EmulationCommandQueue& emulation_command_queue,
                             CRTC::Type crtc_type,
                             QObject *parent = nullptr);

    // Called by the transport event loop.
    void attach_gdb(uint64_t id);
    void request_gdb(uint64_t id, GdbRsp::Request request);
    void disconnect_gdb(uint64_t id);

protected:
    void run() override;

private:
    CpcInputQueue& input_queue;
    CpcFrameExchange& frame_exchange;
    EmulationCommandQueue& emulation_command_queue;
    const CRTC::Type crtc_type;
    std::shared_ptr<GdbRsp::Connection> gdb_connection;
};

#endif // EMULATIONTHREAD_HPP
