#include "GdbTcpServer.hpp"

#include <QTcpSocket>

#include <stdexcept>
#include <utility>

namespace GdbRsp {
namespace {

constexpr auto BufferLimit = 4 * (PacketSize + 4);
constexpr int CloseTimeoutMs = 5000;

} // namespace

TcpServer::TcpServer(uint16_t port, Callbacks callbacks, uint64_t last_session_id)
    : callbacks(std::move(callbacks)), session_id(last_session_id) {
    listener.setMaxPendingConnections(1);
    connect(&listener, &QTcpServer::newConnection, this, &TcpServer::accept_connections);
    close_timeout.setSingleShot(true);
    connect(&close_timeout, &QTimer::timeout, this, &TcpServer::disconnect_client);
    if (!listener.listen(QHostAddress::LocalHost, port)) {
        throw std::runtime_error("Cannot listen for GDB on 127.0.0.1:" + std::to_string(port) +
                                 ": " + listener.errorString().toStdString());
    }
}

TcpServer::~TcpServer() {
    shutdown();
}

void TcpServer::shutdown() {
    listener.close();
    disconnect_client();
}

void TcpServer::accept_connections() {
    while (auto* candidate = listener.nextPendingConnection()) {
        if (socket || !candidate->peerAddress().isLoopback()) {
            candidate->abort();
            candidate->deleteLater();
            continue;
        }
        socket = candidate;
        ++session_id;
        socket->setReadBufferSize(BufferLimit);
        socket->setSocketOption(QAbstractSocket::LowDelayOption, 1);
        connect(socket, &QTcpSocket::readyRead, this, &TcpServer::read_client);
        connect(socket, &QTcpSocket::disconnected, this, &TcpServer::schedule_disconnect);
        session = std::make_unique<Session>(
            [this](std::string_view data) { send(data); },
            [this](Request request) {
                if (request.operation == Operation::Detach) close_timeout.start(CloseTimeoutMs);
                callbacks.request(session_id, std::move(request));
            },
            [this] { schedule_disconnect(); });
        close_timeout.start(CloseTimeoutMs);
        callbacks.attach(session_id);
    }
}

void TcpServer::attached(uint64_t id) {
    if (!socket || id != session_id || disconnect_scheduled) return;
    close_timeout.stop();
    ready = true;
    read_client();
}

void TcpServer::complete(uint64_t id, const Result& result) {
    if (ready && id == session_id && !disconnect_scheduled) session->complete(result);
}

void TcpServer::stopped(uint64_t id, Stop stop) {
    if (ready && id == session_id && !disconnect_scheduled) session->stopped(stop);
}

void TcpServer::read_client() {
    if (!ready || disconnect_scheduled) return;
    const auto data = socket->read(BufferLimit);
    session->receive({data.constData(), static_cast<std::size_t>(data.size())});
}

void TcpServer::send(std::string_view data) {
    if (disconnect_scheduled) return;
    const auto size = static_cast<qint64>(data.size());
    if (socket->bytesToWrite() + size > BufferLimit || socket->write(data.data(), size) != size) {
        schedule_disconnect();
    }
}

void TcpServer::schedule_disconnect() {
    if (disconnect_scheduled) return;
    disconnect_scheduled = true;
    QTimer::singleShot(0, this, [this, id = session_id] {
        if (id == session_id) disconnect_client();
    });
}

void TcpServer::disconnect_client() {
    if (!socket) return;
    close_timeout.stop();
    ready = false;
    disconnect_scheduled = false;
    session.reset();
    socket->disconnect(this);
    socket->abort();
    socket->deleteLater();
    socket = nullptr;
    callbacks.disconnect(session_id);
}

} // namespace GdbRsp
