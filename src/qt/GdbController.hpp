#ifndef GDBCONTROLLER_HPP
#define GDBCONTROLLER_HPP

#include "RspSession.hpp"

#include <atomic>
#include <memory>
#include <variant>

class CPC;

namespace GdbRsp {

struct Attached {};
using Event = std::variant<Attached, Result, Stop>;

struct Connection {
    using Reply = std::function<void(Event)>;

    Connection(uint64_t id, Reply reply) : id(id), reply(std::move(reply)) {}

    const uint64_t id;
    const Reply reply;
    std::atomic_bool open{true};
};

// Emulation owner thread only. The reply callback posts copied results to Qt.
class Controller {
public:
    Controller(CPC& cpc, std::shared_ptr<Connection> connection);
    void attach();
    void detach();
    bool request(const Request& request);
    void state_changed();
    bool is(const std::shared_ptr<Connection>& candidate) const { return connection == candidate; }

private:
    CpcDebug::Session breakpoint_owner(bool hardware) const;

    CPC& cpc;
    std::shared_ptr<Connection> connection;
    bool awaiting_stop = false;
    bool first_run = true;
};

} // namespace GdbRsp

#endif
