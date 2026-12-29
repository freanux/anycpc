#include "RspSession.hpp"

#include <algorithm>
#include <limits>
#include <utility>

namespace GdbRsp {
namespace {

constexpr char hex[] = "0123456789abcdef";
constexpr std::string_view register_names[] = {
    "af", "bc", "de", "hl", "sp", "pc", "ix", "iy", "af'", "bc'", "de'", "hl'", "ir"
};
constexpr std::string_view register_types[] = {
    "af_flags", "uint16", "data_ptr", "data_ptr", "data_ptr", "code_ptr",
    "data_ptr", "data_ptr", "af_flags", "uint16", "data_ptr", "data_ptr", "uint16"
};

bool starts_with(std::string_view text, std::string_view prefix) {
    return text.substr(0, prefix.size()) == prefix;
}

int digit(char value) {
    if (value >= '0' && value <= '9') return value - '0';
    if (value >= 'a' && value <= 'f') return value - 'a' + 10;
    if (value >= 'A' && value <= 'F') return value - 'A' + 10;
    return -1;
}

bool number(std::string_view input, unsigned& result) {
    if (input.empty()) return false;
    result = 0;
    for (char value : input) {
        const int field = digit(value);
        if (field < 0 || result > (std::numeric_limits<unsigned>::max() - field) / 16) return false;
        result = result * 16 + field;
    }
    return true;
}

bool split(std::string_view input, char separator, std::string_view& left, std::string_view& right) {
    const auto position = input.find(separator);
    if (position == input.npos) return false;
    left = input.substr(0, position);
    right = input.substr(position + 1);
    return true;
}

bool escaped_byte(char value) {
    return value == '$' || value == '#' || value == '}' || value == '*';
}

void append_byte(std::string& result, byte value) {
    result += hex[value >> 4];
    result += hex[value & 15];
}

void append_word(std::string& result, word value) {
    append_byte(result, value & 255);
    append_byte(result, value >> 8);
}

bool read_word(std::string_view input, word& result) {
    unsigned raw;
    if (input.size() != 4 || !number(input, raw)) return false;
    result = (raw >> 8) | ((raw & 255) << 8);
    return true;
}

const std::string& target_xml() {
    static const std::string xml = [] {
        std::string result = "<target version=\"1.0\"><architecture>z80</architecture>"
                             "<feature name=\"org.gnu.gdb.z80.cpu\"><flags id=\"af_flags\" size=\"2\">";
        constexpr std::string_view flags[] = {"C", "N", "P/V", "F3", "H", "F5", "Z", "S"};
        for (unsigned i = 0; i < std::size(flags); ++i) {
            const auto bit = std::to_string(i);
            result += "<field name=\"";
            result += flags[i];
            result += "\" start=\"" + bit + "\" end=\"" + bit + "\"/>";
        }
        result += "</flags>";
        for (unsigned i = 0; i < RegisterCount; ++i) {
            result += "<reg name=\"";
            result += register_names[i];
            result += "\" bitsize=\"16\" type=\"";
            result += register_types[i];
            result += "\" regnum=\"" + std::to_string(i) + "\"/>";
        }
        return result + "</feature></target>";
    }();
    return xml;
}

} // namespace

Session::Session(Send send, Submit submit, Close close)
    : send(std::move(send)), submit(std::move(submit)), close(std::move(close)) {}

void Session::receive(std::string_view data) {
    for (char value : data) receive_byte(value);
}

void Session::receive_byte(char value) {
    if (value == '$' && !escaped && !closing) {
        frame = Frame::Payload;
        payload.clear();
        wire_size = checksum = 0;
        valid = true;
        return;
    }
    switch (frame) {
    case Frame::Idle:
        if (value == '+') {
            if (!last_frame.empty() && closing) close();
            last_frame.clear();
        } else if (value == '-' && !last_frame.empty()) {
            send(last_frame);
        } else if (value == '\x03' && pending == Operation::Continue && !interrupt_pending) {
            interrupt_pending = true;
            submit(Request{Operation::Interrupt});
        }
        break;
    case Frame::Payload:
        if (value == '#' && !escaped) {
            frame = Frame::ChecksumHigh;
            break;
        }
        checksum = (checksum + static_cast<unsigned char>(value)) & 255;
        if (wire_size == PacketSize) valid = false;
        if (valid) {
            ++wire_size;
            if (escaped || value != '}') payload += escaped ? (value ^ 0x20) : value;
        }
        escaped = !escaped && value == '}';
        break;
    case Frame::ChecksumHigh:
        if (digit(value) < 0) valid = false;
        received_checksum = std::max(0, digit(value)) * 16;
        frame = Frame::ChecksumLow;
        break;
    case Frame::ChecksumLow:
        frame = Frame::Idle;
        if (!valid || digit(value) < 0 || received_checksum + digit(value) != checksum) {
            send("-");
        } else {
            send("+");
            // The protocol has one outstanding request. In particular, a
            // retransmitted resume must never cause a second guest execution.
            if (!pending && last_frame.empty()) {
                last_request = payload;
                packet(payload);
            } else if (!last_frame.empty() && payload == last_request) {
                send(last_frame);
            }
        }
        break;
    }
}

void Session::reply(std::string_view payload) {
    std::string encoded = "$";
    unsigned checksum = 0;
    for (char value : payload) {
        if (escaped_byte(value)) {
            encoded += '}';
            checksum += '}';
            value ^= 0x20;
        }
        encoded += value;
        checksum += static_cast<unsigned char>(value);
    }
    encoded += '#';
    append_byte(encoded, checksum & 255);
    last_frame = std::move(encoded);
    send(last_frame);
}

void Session::request(Request request) {
    pending = request.operation;
    submit(std::move(request));
}

std::string Session::stop_reply() const {
    if (last_stop.reason == Stop::Interrupt) return "T02thread:1;";
    std::string result = "T05thread:1;";
    if (last_stop.reason == Stop::SoftwareBreakpoint && swbreak) result += "swbreak:;";
    if (last_stop.reason == Stop::HardwareBreakpoint && hwbreak) result += "hwbreak:;";
    const char* watch_field = nullptr;
    switch (last_stop.reason) {
    case Stop::WriteWatchpoint: watch_field = "watch:"; break;
    case Stop::ReadWatchpoint: watch_field = "rwatch:"; break;
    case Stop::AccessWatchpoint: watch_field = "awatch:"; break;
    default: break;
    }
    if (watch_field) {
        result += watch_field;
        append_byte(result, last_stop.address >> 8);
        append_byte(result, last_stop.address & 255);
        result += ';';
    }
    return result;
}

void Session::stopped(Stop stop) {
    if (pending != Operation::Continue && pending != Operation::Step) return;
    pending.reset();
    interrupt_pending = false;
    last_stop = stop;
    reply(stop_reply());
}

void Session::complete(const Result& result) {
    if (!pending) return;
    if (!result.ok) {
        pending.reset();
        interrupt_pending = false;
        read_register.reset();
        reply("E01");
        return;
    }
    std::string output;
    switch (*pending) {
    case Operation::ReadRegisters:
        if (read_register) append_word(output, result.registers[*read_register]);
        else for (word value : result.registers) append_word(output, value);
        read_register.reset();
        break;
    case Operation::ReadMemory:
        for (byte value : result.bytes) append_byte(output, value);
        break;
    case Operation::Continue:
    case Operation::Step:
    case Operation::Interrupt:
        return;
    case Operation::ResetHalt:
        last_stop = Stop::Trap;
        output = "OK";
        break;
    case Operation::Detach:
        closing = true;
        [[fallthrough]];
    default:
        output = "OK";
        break;
    }
    pending.reset();
    reply(output);
}

void Session::packet(std::string_view payload) {
    if (payload == "qSupported" || starts_with(payload, "qSupported:")) {
        swbreak = hwbreak = false;
        auto features = payload.substr(std::min(payload.size(), sizeof("qSupported:") - 1));
        while (!features.empty()) {
            const auto end = features.find(';');
            const auto entry = features.substr(0, end);
            swbreak |= entry == "swbreak+";
            hwbreak |= entry == "hwbreak+";
            if (end == features.npos) break;
            features.remove_prefix(end + 1);
        }
        return reply("PacketSize=1000;qXfer:features:read+;vContSupported+;swbreak+;hwbreak+");
    }
    constexpr std::string_view xml_query = "qXfer:features:read:target.xml:";
    std::string_view first, second;
    if (starts_with(payload, xml_query)) {
        unsigned offset, size;
        if (!split(payload.substr(xml_query.size()), ',', first, second) ||
            !number(first, offset) || !number(second, size) || size == 0) return reply("E01");
        const auto& xml = target_xml();
        if (offset >= xml.size()) return reply("l");
        const auto count = std::min<std::size_t>({size, (PacketSize - 1) / 2, xml.size() - offset});
        return reply((offset + count == xml.size() ? "l" : "m") + xml.substr(offset, count));
    }
    if (payload == "?") return reply(stop_reply());
    if (payload == "qC") return reply("QC1");
    if (payload == "qfThreadInfo") return reply("m1");
    if (payload == "qsThreadInfo") return reply("l");
    if (payload == "qAttached") return reply("1");
    constexpr std::string_view monitor_prefix = "qRcmd,";
    if (starts_with(payload, monitor_prefix)) {
        constexpr std::string_view reset_halt = "reset halt";
        const auto command = payload.substr(monitor_prefix.size());
        if (command.size() % 2 != 0) return reply("E01");
        bool matches = command.size() == 2 * reset_halt.size();
        for (std::size_t i = 0; i < command.size() / 2; ++i) {
            unsigned value;
            if (!number(command.substr(2 * i, 2), value)) return reply("E01");
            matches = matches && value == static_cast<unsigned char>(reset_halt[i]);
        }
        if (matches) return request(Request{Operation::ResetHalt});
        std::string output;
        for (char value : std::string_view("Unknown monitor command\n")) append_byte(output, value);
        return reply(output);
    }
    if (payload == "vCont?") return reply("vCont;c;s");
    if (payload == "D") return request(Request{Operation::Detach});
    if (payload == "g") return request(Request{Operation::ReadRegisters});
    if (payload.empty()) return reply("");
    const auto arguments = payload.substr(1);
    switch (payload[0]) {
    case 'H':
        if (arguments == "g1" || arguments == "g0" || arguments == "g-1" ||
            arguments == "c1" || arguments == "c0" || arguments == "c-1") return reply("OK");
        return reply("E01");
    case 'T':
        return reply(arguments == "1" ? "OK" : "E01");
    case 'p': {
        unsigned index;
        if (!number(arguments, index) || index >= RegisterCount) return reply("E01");
        read_register = index;
        return request(Request{Operation::ReadRegisters});
    }
    case 'P': {
        Request write{Operation::WriteRegister};
        if (!split(arguments, '=', first, second) || !number(first, write.address) ||
            write.address >= RegisterCount || !read_word(second, write.registers[write.address])) return reply("E01");
        return request(std::move(write));
    }
    case 'G': {
        Request write{Operation::WriteRegisters};
        if (arguments.size() != RegisterCount * 4) return reply("E01");
        for (unsigned i = 0; i < RegisterCount; ++i) {
            if (!read_word(arguments.substr(i * 4, 4), write.registers[i])) return reply("E01");
        }
        return request(std::move(write));
    }
    case 'm':
    case 'M': {
        const bool writing = payload[0] == 'M';
        Request memory{writing ? Operation::WriteMemory : Operation::ReadMemory};
        std::string_view range = arguments, data;
        if ((writing && !split(arguments, ':', range, data)) ||
            !split(range, ',', first, second) || !number(first, memory.address) ||
            !number(second, memory.size) || memory.address > 0xffff ||
            memory.size > std::min(PacketSize / 2, 0x10000u - memory.address)) return reply("E01");
        if (writing) {
            if (data.size() != memory.size * 2) return reply("E01");
            for (unsigned i = 0; i < memory.size; ++i) {
                unsigned value;
                if (!number(data.substr(i * 2, 2), value)) return reply("E01");
                memory.bytes.push_back(value);
            }
        }
        return request(std::move(memory));
    }
    case 'Z':
    case 'z': {
        if (arguments.empty()) return reply("E01");
        if (arguments[0] < '0' || arguments[0] > '4') return reply("");
        const bool watching = arguments[0] >= '2';
        Request point{watching ? Operation::Watchpoint : Operation::Breakpoint};
        std::string_view type, range;
        if (!split(arguments, ',', type, range) || type.size() != 1 ||
            !split(range, ',', first, second) || !number(first, point.address) ||
            point.address > 0xffff || !number(second, point.size)) return reply("E01");
        if (watching ? !point.size || point.size > 0x10000u - point.address : point.size > 0xffff) return reply("E01");
        if (type == "3") point.watchpoint = CpcDebug::WatchpointType::Read;
        if (type == "4") point.watchpoint = CpcDebug::WatchpointType::Access;
        point.hardware = type == "1";
        point.insert = payload[0] == 'Z';
        return request(std::move(point));
    }
    case 'v':
        if (starts_with(payload, "vCont;")) {
            auto action = payload.substr(6);
            if (action == "c" || action == "c:1") return request(Request{Operation::Continue});
            if (action == "s" || action == "s:1") return request(Request{Operation::Step});
            return reply("E01");
        }
        break;
    case 'c':
    case 's': {
        Request run{payload[0] == 'c' ? Operation::Continue : Operation::Step};
        run.has_address = !arguments.empty();
        if (run.has_address && (!number(arguments, run.address) || run.address > 0xffff)) return reply("E01");
        return request(std::move(run));
    }
    }
    reply("");
}

} // namespace GdbRsp
