#ifndef RSPSESSION_HPP
#define RSPSESSION_HPP

#include "CpcDebug.hpp"

#include <array>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace GdbRsp {

inline constexpr unsigned PacketSize = 0x1000;
inline constexpr unsigned RegisterCount = 13;

enum class Operation {
    ReadRegisters, WriteRegister, WriteRegisters, ReadMemory, WriteMemory,
    Breakpoint, Watchpoint, Continue, Step, Interrupt, ResetHalt, Detach
};

struct Request {
    explicit Request(Operation operation) : operation(operation) {}

    Operation operation;
    // Logical address, or register index for WriteRegister.
    unsigned address = 0;
    unsigned size = 0;
    std::array<word, RegisterCount> registers{};
    std::vector<byte> bytes;
    bool has_address = false;
    bool hardware = false;
    bool insert = false;
    CpcDebug::WatchpointType watchpoint = CpcDebug::WatchpointType::Write;
};

struct Stop {
    enum Reason { Trap, Interrupt, SoftwareBreakpoint, HardwareBreakpoint, WriteWatchpoint, ReadWatchpoint, AccessWatchpoint };
    Stop(Reason reason, word address = 0) : reason(reason), address(address) {}

    Reason reason;
    word address;
};

struct Result {
    bool ok = true;
    std::array<word, RegisterCount> registers{};
    std::vector<byte> bytes;
};

class Session {
public:
    using Send = std::function<void(std::string_view)>;
    using Submit = std::function<void(Request)>;
    using Close = std::function<void()>;

    Session(Send send, Submit submit, Close close);
    void receive(std::string_view data);
    void complete(const Result& result);
    void stopped(Stop stop);

private:
    enum class Frame { Idle, Payload, ChecksumHigh, ChecksumLow };
    void receive_byte(char value);
    void packet(std::string_view payload);
    void request(Request request);
    void reply(std::string_view payload);
    std::string stop_reply() const;

    Send send;
    Submit submit;
    Close close;
    Frame frame = Frame::Idle;
    std::string payload;
    unsigned checksum = 0;
    unsigned received_checksum = 0;
    unsigned wire_size = 0;
    bool escaped = false;
    bool valid = true;
    bool swbreak = false;
    bool hwbreak = false;
    bool interrupt_pending = false;
    bool closing = false;
    std::optional<Operation> pending;
    std::string last_request;
    std::string last_frame;
    std::optional<unsigned> read_register;
    Stop last_stop = Stop::Trap;
};

} // namespace GdbRsp

#endif
