#ifndef GDBTCPSERVER_HPP
#define GDBTCPSERVER_HPP

#include "RspSession.hpp"

#include <QHostAddress>
#include <QTcpServer>
#include <QTimer>

#include <memory>

class QTcpSocket;

namespace GdbRsp {

// All methods and socket callbacks run on this object's Qt event-loop thread.
class TcpServer final : public QObject {
public:
    struct Callbacks {
        std::function<void(uint64_t)> attach;
        std::function<void(uint64_t, Request)> request;
        std::function<void(uint64_t)> disconnect;
    };

    TcpServer(uint16_t port, Callbacks callbacks, uint64_t last_session_id = 0);
    ~TcpServer() override;
    QHostAddress address() const { return listener.serverAddress(); }
    uint16_t port() const { return listener.serverPort(); }
    void pause_accepting() { listener.pauseAccepting(); }
    void resume_accepting() { listener.resumeAccepting(); }
    void attached(uint64_t id);
    void complete(uint64_t id, const Result& result);
    void stopped(uint64_t id, Stop stop);
    void shutdown();

private:
    void accept_connections();
    void read_client();
    void send(std::string_view data);
    void schedule_disconnect();
    void disconnect_client();

    Callbacks callbacks;
    QTcpServer listener;
    QTimer close_timeout;
    QTcpSocket* socket = nullptr;
    std::unique_ptr<Session> session;
    uint64_t session_id = 0;
    bool ready = false;
    bool disconnect_scheduled = false;
};

} // namespace GdbRsp

#endif
