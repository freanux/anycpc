#include "GdbController.hpp"

#include "CPC.hpp"

namespace GdbRsp {
namespace {

using CpcDebug::Register;

constexpr Register registers[] = {
    Register::AF, Register::BC, Register::DE, Register::HL, Register::SP, Register::PC,
    Register::IX, Register::IY, Register::AFAlt, Register::BCAlt, Register::DEAlt, Register::HLAlt, Register::I
};
static_assert(std::size(registers) == RegisterCount);

std::array<word, RegisterCount> read_registers(CPC& cpc) {
    const auto cpu = cpc.debug_cpu_state();
    return {cpu.af, cpu.bc, cpu.de, cpu.hl, cpu.sp, cpu.pc, cpu.ix, cpu.iy,
            cpu.af_alt, cpu.bc_alt, cpu.de_alt, cpu.hl_alt, static_cast<word>((cpu.i << 8) | cpu.r)};
}

void write_register(CPC& cpc, unsigned index, word value) {
    // Session validates widths and register numbers. The owner checks Paused
    // before any write, so each constituent write of G or IR is valid.
    if (index == RegisterCount - 1) {
        cpc.debug_write_register(Register::I, value >> 8);
        cpc.debug_write_register(Register::R, value & 255);
    } else {
        cpc.debug_write_register(registers[index], value);
    }
}

} // namespace

Controller::Controller(CPC& cpc, std::shared_ptr<Connection> connection)
    : cpc(cpc), connection(std::move(connection)) {}

CpcDebug::Session Controller::breakpoint_owner(bool hardware) const {
    // Each type has an independent identity at the same fetch address.
    return static_cast<CpcDebug::Session>(2 * connection->id + hardware);
}

void Controller::attach() {
    cpc.pause();
    connection->reply(Attached{});
}

void Controller::detach() {
    awaiting_stop = false;
    cpc.debug_clear_logical_breakpoints(breakpoint_owner(false));
    cpc.debug_clear_logical_breakpoints(breakpoint_owner(true));
    cpc.debug_clear_watchpoints(static_cast<CpcDebug::Session>(connection->id));
    if (cpc.get_execution_mode() == CPC::ExecutionMode::StepInto) cpc.pause();
}

bool Controller::request(const Request& request) {
    if (!connection->open.load()) return false;
    const bool paused = cpc.get_execution_mode() == CPC::ExecutionMode::Paused;
    if (request.operation == Operation::Interrupt) {
        if (awaiting_stop && !paused) cpc.pause();
        return false;
    }

    Result result;
    if (!paused) {
        result.ok = false;
        connection->reply(std::move(result));
        return false;
    }

    using CpcDebug::Error;
    switch (request.operation) {
    case Operation::ReadRegisters:
        result.registers = read_registers(cpc);
        break;
    case Operation::WriteRegister:
        write_register(cpc, request.address, request.registers[request.address]);
        break;
    case Operation::WriteRegisters:
        for (unsigned i = 0; i < RegisterCount; ++i) write_register(cpc, i, request.registers[i]);
        break;
    case Operation::ReadMemory:
        result.ok = cpc.debug_read_memory(CpcDebug::LogicalAddress{request.address}, request.size,
                                          result.bytes) == Error::None;
        break;
    case Operation::WriteMemory:
        result.ok = cpc.debug_write_memory(CpcDebug::LogicalAddress{request.address}, request.bytes) == Error::None;
        break;
    case Operation::Breakpoint:
        result.ok = cpc.debug_set_logical_breakpoint(
            breakpoint_owner(request.hardware), {request.address}, request.insert,
            request.hardware ? CpcDebug::LogicalBreakpointOrder::Append : CpcDebug::LogicalBreakpointOrder::FirstLogical
        ) == Error::None;
        break;
    case Operation::Watchpoint:
        result.ok = cpc.debug_set_watchpoint(static_cast<CpcDebug::Session>(connection->id), request.watchpoint,
                                            {request.address}, request.size, request.insert) == Error::None;
        break;
    case Operation::ResetHalt:
        // A paused CPC resets and reports its stop before any fetch.
        cpc.reset();
        break;
    case Operation::Continue:
    case Operation::Step:
        // The attach stop did not report any pre-existing local breakpoint
        // as its cause. Preserve its local bypass if GDB detaches without running.
        if (first_run) cpc.debug_clear_resume_bypass();
        first_run = false;
        if (request.has_address) cpc.debug_write_register(Register::PC, request.address);
        awaiting_stop = true;
        if (request.operation == Operation::Step) cpc.step_into(CpcDebug::StepBreakpointPolicy::Ignore);
        else cpc.resume();
        return false;
    case Operation::Interrupt:
    case Operation::Detach:
        return false; // Handled by the interrupt and ownership paths.
    }
    const bool modified = result.ok && (request.operation == Operation::WriteRegister ||
                                        request.operation == Operation::WriteRegisters ||
                                        request.operation == Operation::WriteMemory ||
                                        request.operation == Operation::Breakpoint);
    connection->reply(std::move(result));
    return modified;
}

void Controller::state_changed() {
    if (!awaiting_stop || cpc.get_execution_mode() != CPC::ExecutionMode::Paused) return;
    const auto event = cpc.debug_last_stop();
    if (!event) return;
    awaiting_stop = false;

    Stop stop = Stop::Trap;
    if (event->reason == CpcDebug::StopReason::Pause) {
        stop = Stop::Interrupt;
    } else if (event->reason == CpcDebug::StopReason::LogicalBreakpoint) {
        if (event->session == breakpoint_owner(false)) stop = Stop::SoftwareBreakpoint;
        if (event->session == breakpoint_owner(true)) stop = Stop::HardwareBreakpoint;
    } else if (event->watchpoint && event->session == static_cast<CpcDebug::Session>(connection->id)) {
        Stop::Reason reason = Stop::AccessWatchpoint;
        if (event->watchpoint->type == CpcDebug::WatchpointType::Write) reason = Stop::WriteWatchpoint;
        if (event->watchpoint->type == CpcDebug::WatchpointType::Read) reason = Stop::ReadWatchpoint;
        stop = {reason, event->watchpoint->address};
    }
    if (connection->open.load()) connection->reply(stop);
}

} // namespace GdbRsp
