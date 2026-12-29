#include "Z80.hpp"

#include <iterator>

namespace {

constexpr std::array<byte, 256> make_parity_table() {
    std::array<byte, 256> table{};
    for (std::size_t value = 0; value < table.size(); ++value) {
        byte parity = 1;
        for (byte bit = 0; bit < 8; ++bit) {
            if (value & (std::size_t{1} << bit)) {
                parity = static_cast<byte>(1 - parity);
            }
        }
        table[value] = parity;
    }
    return table;
}

// Timing entries follow the execution core's accounting: a prefix fetch is
// charged by its caller, and output handlers charge the last four T-states.
constexpr byte fetch = 4;
constexpr byte memory_cycle = 4;
constexpr byte output_tail = 4;

constexpr byte base_t_states(byte opcode) {
    const int group = opcode >> 6;
    const int reg = (opcode >> 3) & 7;
    const int operation = opcode & 7;

    if (group == 0) {
        switch (operation) {
        case 0: // NOP, EX AF,AF', DJNZ, JR and JR cc
            if (reg < 2) {
                return fetch;
            }
            return reg < 4 ? fetch + 2 * memory_cycle : fetch + memory_cycle;
        case 1: // LD rr,nn or ADD HL,rr
            return fetch + 2 * memory_cycle;
        case 2: // LD via BC/DE, (nn) and HL, or (nn) and A
            if (reg < 4) {
                return fetch + memory_cycle;
            }
            return reg < 6 ? fetch + 4 * memory_cycle : fetch + 3 * memory_cycle;
        case 3: // INC/DEC rr
            return 8;
        case 4: // INC r
        case 5: // DEC r
            return reg == 6 ? fetch + 2 * memory_cycle : fetch;
        case 6: // LD r,n
            return reg == 6 ? fetch + 2 * memory_cycle : fetch + memory_cycle;
        default: // Accumulator rotates, DAA, CPL, SCF and CCF
            return fetch;
        }
    }
    if (group == 1) { // LD r,r and HALT
        const bool accesses_memory = opcode != 0x76 && (reg == 6 || operation == 6);
        return accesses_memory ? fetch + memory_cycle : fetch;
    }
    if (group == 2) { // ALU A,r
        return operation == 6 ? fetch + memory_cycle : fetch;
    }

    switch (operation) {
    case 0: // RET cc, untaken
        return 8;
    case 1: // POP, RET, EXX, JP (HL) and LD SP,HL
        if ((reg & 1) == 0 || opcode == 0xc9) {
            return fetch + 2 * memory_cycle;
        }
        return opcode == 0xf9 ? 8 : fetch;
    case 2: // JP cc,nn
    case 4: // CALL cc,nn, untaken
        return fetch + 2 * memory_cycle;
    case 3:
        switch (opcode) {
        case 0xc3: // JP nn
        case 0xdb: // IN A,(n)
            return 12;
        case 0xd3: // OUT (n),A
            return 12 - output_tail;
        case 0xe3: // EX (SP),HL
            return 24;
        default: // CB, EX DE,HL, DI and EI
            return fetch;
        }
    case 5: // PUSH, CALL nn, or DD/ED/FD prefix
        if ((reg & 1) == 0) {
            return 16;
        }
        return opcode == 0xcd ? 20 : fetch;
    case 6: // ALU A,n
        return fetch + memory_cycle;
    default: // RST
        return 16;
    }
}

constexpr byte cb_t_states(byte opcode) {
    if ((opcode & 7) != 6) {
        return fetch;
    }
    const bool is_bit_test = (opcode >> 6) == 1;
    return fetch + memory_cycle + (is_bit_test ? 0 : memory_cycle);
}

constexpr byte ed_t_states(byte opcode) {
    if (opcode >= 0x40 && opcode < 0x80) {
        switch (opcode & 7) {
        case 0: // IN r,(C)
            return 12;
        case 1: // OUT (C),r
            return 12 - output_tail;
        case 2: // SBC/ADC HL,rr
            return 12;
        case 3: // LD (nn),rr or LD rr,(nn)
            return fetch + 4 * memory_cycle;
        case 5: // RETN and RETI, including aliases
            return fetch + 2 * memory_cycle;
        case 7:
            if (opcode < 0x60) { // LD I/R,A and LD A,I/R
                return 8;
            }
            return opcode < 0x70 ? 16 : fetch; // RRD/RLD or undefined
        default: // NEG and IM, including aliases
            return fetch;
        }
    }

    // A0-A3, A8-AB, B0-B3 and B8-BB are the block instruction families.
    switch (opcode & 0xe7) {
    case 0xa0: // LDI/LDD and repeat variants
    case 0xa2: // INI/IND and repeat variants
        return 16;
    case 0xa1: // CPI/CPD and repeat variants
        return 12;
    case 0xa3: // OUTI/OUTD and repeat variants
        return 16 - output_tail;
    default:
        return fetch;
    }
}

constexpr byte indexed_t_states(byte opcode) {
    const int group = opcode >> 6;
    const bool memory_operand = (opcode & 7) == 6;
    const bool memory_destination = ((opcode >> 3) & 7) == 6;
    if ((group == 1 && opcode != 0x76 && (memory_operand || memory_destination))
        || (group == 2 && memory_operand)) {
        return 16; // LD or ALU via (IX/IY+d)
    }
    switch (opcode) {
    case 0x34: // INC (IX/IY+d)
    case 0x35: // DEC (IX/IY+d)
    case 0x36: // LD (IX/IY+d),n
        return 20;
    default:
        return base_t_states(opcode);
    }
}

constexpr byte indexed_cb_t_states(byte opcode) {
    // Register writeback on undocumented forms adds no bus cycle.
    return (opcode >> 6) == 1 ? 16 : 20;
}

constexpr byte extra_t_states(byte opcode) {
    if ((opcode & 0xf4) == 0xb0) {
        // ED block repeats. The current model charges 8 T-states for compare repeats.
        return (opcode & 3) == 1 ? 8 : 4;
    }
    if (opcode == 0x10 || (opcode & 0xe7) == 0x20) {
        return 4; // Taken DJNZ or JR cc
    }
    switch (opcode & 0xc7) {
    case 0xc0: // Taken RET cc
    case 0xc4: // Taken CALL cc
        return 8;
    default:
        return 0;
    }
}

} // namespace

const std::array<byte, 256> Z80::parity = make_parity_table();

constexpr Z80::OpcodeTimingTable Z80::make_timing_table(byte (*t_states_for)(byte)) {
    OpcodeTimingTable table{};
    for (unsigned int opcode = 0; opcode < std::size(table.entries); ++opcode) {
        table.entries[opcode] = t_states_for(static_cast<byte>(opcode));
    }
    return table;
}

const Z80::OpcodeTimingTable Z80::base_opcode_t_states = make_timing_table(base_t_states);
const Z80::OpcodeTimingTable Z80::cb_opcode_t_states = make_timing_table(cb_t_states);
const Z80::OpcodeTimingTable Z80::ed_opcode_t_states = make_timing_table(ed_t_states);
const Z80::OpcodeTimingTable Z80::indexed_opcode_t_states = make_timing_table(indexed_t_states);
const Z80::OpcodeTimingTable Z80::indexed_cb_opcode_t_states = make_timing_table(indexed_cb_t_states);
const Z80::OpcodeTimingTable Z80::extra_opcode_t_states = make_timing_table(extra_t_states);

Z80::Z80(Memory& memory, Debugger& debugger, GateArray& gatearray) : memory(memory), debugger(debugger), gatearray(gatearray) {
    reset();
}

void Z80::reset() {
    reg_PC = 0;
    reg_SP = 0;
    reg_A = 0;
    set_F(0);
    set_BC(0);
    reg_DE = 0;
    reg_HL = 0;

    reg_AF_ = 0;
    reg_BC_ = 0;
    reg_DE_ = 0;
    reg_HL_ = 0;

    reg_IX = 0;
    reg_IY = 0;
    refresh_latch = 0;
    refresh_counter = 0;

    int_I = 0;
    int_IFF1 = 0;
    int_IFF2 = 0;
    int_IM = 0;

    interrupt_pending = 0;
    halted = 0;
    ei_counter = 0;
    t_states = 0;
    irq_timing_adjustment = 0;
}

void Z80::adc_a(byte b) {
    const byte a = reg_A;
    const byte carry = f_C ? 1 : 0;
    const dword wide_result = static_cast<dword>(a) + b + carry;
    const byte result = static_cast<byte>(wide_result);

    f_S = ((result & F_S) != 0);
    f_3 = ((result & F_3) != 0);
    f_5 = ((result & F_5) != 0);
    f_Z = (result == 0);
    f_C = ((wide_result & 0x100) != 0);
    f_PV = (((a ^ static_cast<byte>(~b)) & (a ^ result) & 0x80) != 0);
    f_H = (((a & 0x0f) + (b & 0x0f) + carry) > 0x0f);
    f_N = 0;

    reg_A = result;
}

word Z80::adc_16(word a, word b) {
    const word carry = f_C ? 1 : 0;
    const dword wide_result = static_cast<dword>(a) + b + carry;
    const word result = static_cast<word>(wide_result);

    f_S = ((result & 0x8000) != 0);
    f_3 = ((result & 0x0800) != 0);
    f_5 = ((result & 0x2000) != 0);
    f_Z = (result == 0);
    f_C = ((wide_result & 0x10000) != 0);
    f_PV = (((a ^ static_cast<word>(~b)) & (a ^ result) & 0x8000) != 0);
    f_H = (((a & 0x0fff) + (b & 0x0fff) + carry) > 0x0fff);
    f_N = 0;

    return result;
}

void Z80::add_a(byte b) {
    const byte a = reg_A;
    const word wide_result = static_cast<word>(a) + b;
    const byte result = static_cast<byte>(wide_result);

    f_S = ((result & F_S) != 0);
    f_3 = ((result & F_3) != 0);
    f_5 = ((result & F_5) != 0);
    f_Z = (result == 0);
    f_C = ((wide_result & 0x100) != 0);
    f_PV = (((a ^ static_cast<byte>(~b)) & (a ^ result) & 0x80) != 0);
    f_H = (((a & 0x0f) + (b & 0x0f)) > 0x0f);
    f_N = 0;

    reg_A = result;
}

word Z80::add_16(word a, word b) {
    const dword wide_result = static_cast<dword>(a) + b;
    const word result = static_cast<word>(wide_result);

    f_3 = ((result & 0x0800) != 0);
    f_5 = ((result & 0x2000) != 0);
    f_C = ((wide_result & 0x10000) != 0);
    f_H = (((a & 0x0fff) + (b & 0x0fff)) > 0x0fff);
    f_N = 0;

    return result;
}

void Z80::and_a(byte value) {
    reg_A &= value;

    f_S = ((reg_A & F_S) != 0);
    f_3 = ((reg_A & F_3) != 0);
    f_5 = ((reg_A & F_5) != 0);
    f_H = 1;
    f_PV = parity[reg_A];
    f_Z = (reg_A == 0);
    f_N = 0;
    f_C = 0;
}

void Z80::bit(byte mask, byte value) {
    const bool is_bit_set = (value & mask) != 0;

    f_N = 0;
    f_H = true;
    f_3 = ((value & F_3) != 0);
    f_5 = ((value & F_5) != 0);
    if (mask == F_S) {
        f_S = is_bit_set;
    } else {
        f_S = 0;
    }
    f_Z = !is_bit_set;
    f_PV = f_Z;
}

void Z80::cp_a(byte b) {
    const byte a = reg_A;
    const dword wide_result = static_cast<dword>(a) - b;
    const byte result = static_cast<byte>(wide_result);

    f_S = ((result & F_S) != 0);
    f_3 = ((b & F_3) != 0);          // ist das richtig?????????
    f_5 = ((b & F_5) != 0);
    f_N = true;
    f_Z = (result == 0);
    f_C = ((wide_result & 0x100) != 0);
    f_H = ((a & 0x0f) < (b & 0x0f));
    f_PV = (((a ^ b) & (a ^ result) & 0x80) != 0);
}

void Z80::cpl_a() {
    reg_A = (reg_A ^ 0xff);

    f_3 = ((reg_A & F_3) != 0);
    f_5 = ((reg_A & F_5) != 0);
    f_H = true;
    f_N = true;
}

void Z80::sub_a(byte b) {
    const byte a = reg_A;
    const dword wide_result = static_cast<dword>(a) - b;
    const byte result = static_cast<byte>(wide_result);

    f_S = ((result & F_S) != 0);
    f_3 = ((result & F_3) != 0);
    f_5 = ((result & F_5) != 0);
    f_Z = (result == 0);
    f_C = ((wide_result & 0x100) != 0);
    f_PV = (((a ^ b) & (a ^ result) & 0x80) != 0);
    f_H = ((a & 0x0f) < (b & 0x0f));
    f_N = true;

    reg_A = result;
}

void Z80::daa_a() {
    byte ans;
    byte increment;
    bool carry;

    increment = 0;
    ans = reg_A;
    carry = f_C;

    if ((f_H) || ((ans & 0xF) > 0x9)) increment |= 0x06;
    if ((carry) || (ans >0x9F)) increment |= 0x60;
    if ((ans > 0x8F) && ((ans & 0xF) > 9)) increment |= 0x60;
    if (ans > 0x99) carry = true;
    if (f_N) {
        sub_a(increment);
    } else {
        add_a(increment);
    }
    ans = reg_A;
    f_C = carry;
    f_PV = parity[ans];
}

void Z80::ex_af_af() {
    const word t = make_word(reg_A, get_F());
    set_AF(reg_AF_);
    reg_AF_ = t;
}

byte Z80::rlc(byte value) {
    const bool carry = (value & 0x80) != 0;
    const byte result = static_cast<byte>((value << 1) | (carry ? 1 : 0));

    f_S = ((result & F_S) != 0);
    f_3 = ((result & F_3) != 0);
    f_5 = ((result & F_5) != 0);
    f_Z = (result == 0);
    f_PV = parity[result];
    f_H = 0;
    f_N = 0;
    f_C = carry;

    return result;
}

void Z80::set_AF(word v) {
    reg_A = high_byte(v);
    set_F(low_byte(v));
}

void Z80::set_F(byte b) {
    f_S = ((b & F_S) != 0);
    f_Z = ((b & F_Z) != 0);
    f_5 = ((b & F_5) != 0);
    f_H = ((b & F_H) != 0);
    f_3 = ((b & F_3) != 0);
    f_PV = ((b & F_PV) != 0);
    f_N = ((b & F_N) != 0);
    f_C = ((b & F_C) != 0);
}

byte Z80::get_F() {
    byte F = 0;

    if (f_S) F += F_S;
    if (f_Z) F += F_Z;
    if (f_5) F += F_5;
    if (f_H) F += F_H;
    if (f_3) F += F_3;
    if (f_PV) F += F_PV;
    if (f_N) F += F_N;
    if (f_C) F += F_C;

    return F;
}

word Z80::get_AF() {
    return make_word(reg_A, get_F());
}

void Z80::set_D(byte value) {
    reg_DE = static_cast<word>((static_cast<word>(value) << 8) | (reg_DE & 0x00ff));
}

void Z80::set_E(byte value) {
    reg_DE = static_cast<word>((reg_DE & 0xff00) | value);
}

void Z80::set_H(byte value) {
    reg_HL = static_cast<word>((static_cast<word>(value) << 8) | (reg_HL & 0x00ff));
}

void Z80::set_L(byte value) {
    reg_HL = static_cast<word>((reg_HL & 0xff00) | value);
}

void Z80::rrc_a() {
    int c = ((reg_A & 0x01) != 0);

    if (c) {
        reg_A = ((reg_A >> 1) | 0x80);
    } else {
        reg_A = (reg_A >> 1);
    }

    f_3 = ((reg_A & F_3) != 0);
    f_5 = ((reg_A & F_5) != 0);
    f_N = 0;
    f_H = 0;
    f_C = c;
}

byte Z80::rl(byte value) {
    const bool carry = (value & 0x80) != 0;
    const byte result = static_cast<byte>((value << 1) | (f_C ? 1 : 0));

    f_S = ((result & F_S) != 0);
    f_3 = ((result & F_3) != 0);
    f_5 = ((result & F_5) != 0);
    f_Z = (result == 0);
    f_PV = parity[result];
    f_H = 0;
    f_N = 0;
    f_C = carry;

    return result;
}

void Z80::rl_a() {
    const bool carry = (reg_A & 0x80) != 0;
    const byte result = static_cast<byte>((reg_A << 1) | (f_C ? 1 : 0));

    f_3 = ((result & F_3) != 0);
    f_5 = ((result & F_5) != 0);
    f_N = 0;
    f_H = 0;
    f_C = carry;
    reg_A = result;
}

void Z80::rlc_a() {
    const bool carry = (reg_A & 0x80) != 0;
    reg_A = static_cast<byte>((reg_A << 1) | (carry ? 1 : 0));
    f_3 = ((reg_A & F_3) != 0);
    f_5 = ((reg_A & F_5) != 0);
    f_N = 0;
    f_H = 0;
    f_C = carry;
}

byte Z80::rr(byte value) {
    const bool carry = (value & 0x01) != 0;
    const byte result = static_cast<byte>((value >> 1) | (f_C ? 0x80 : 0));
    f_S = ((result & F_S) != 0);
    f_3 = ((result & F_3) != 0);
    f_5 = ((result & F_5) != 0);
    f_Z = (result == 0);
    f_PV = parity[result];
    f_N = 0;
    f_H = 0;
    f_C = carry;

    return result;
}

void Z80::rr_a() {
    const bool carry = (reg_A & 0x01) != 0;
    const byte result = static_cast<byte>((reg_A >> 1) | (f_C ? 0x80 : 0));
    f_3 = ((result & F_3) != 0);
    f_5 = ((result & F_5) != 0);
    f_N = 0;
    f_H = 0;
    f_C = carry;
    reg_A = result;
}

byte Z80::rrc(byte value) {
    const bool carry = (value & 0x01) != 0;
    const byte result = static_cast<byte>((value >> 1) | (carry ? 0x80 : 0));

    f_S = ((result & F_S) != 0);
    f_3 = ((result & F_3) != 0);
    f_5 = ((result & F_5) != 0);
    f_Z = (result == 0);
    f_PV = parity[result];
    f_H = 0;
    f_N = 0;
    f_C = carry;

    return result;
}

void Z80::rrd_a() {
    const byte memory_value = memory.read_cpu_byte(reg_HL);
    const byte result = static_cast<byte>((reg_A & 0xf0) | (memory_value & 0x0f));
    const byte rotated_memory = static_cast<byte>((memory_value >> 4) | (reg_A << 4));

    memory.write_cpu_byte(reg_HL, rotated_memory);
    f_S = ((result & F_S) != 0);
    f_3 = ((result & F_3) != 0);
    f_5 = ((result & F_5) != 0);
    f_Z = (result == 0);
    f_PV = parity[result];
    f_H = 0;
    f_N = 0;

    reg_A = result;
}

void Z80::sbc_a(byte b) {
    const byte a = reg_A;
    const byte carry = f_C ? 1 : 0;
    const dword wide_result = static_cast<dword>(a) - b - carry;
    const byte result = static_cast<byte>(wide_result);

    f_S = ((result & F_S) != 0);
    f_3 = ((result & F_3) != 0);
    f_5 = ((result & F_5) != 0);
    f_Z = (result == 0);
    f_C = ((wide_result & 0x100) != 0);
    f_PV = (((a ^ b) & (a ^ result) & 0x80) != 0);
    f_H = ((a & 0x0f) < ((b & 0x0f) + carry));
    f_N = true;

    reg_A = result;
}

word Z80::sbc_16(word a, word b) {
    const word carry = f_C ? 1 : 0;
    const dword wide_result = static_cast<dword>(a) - b - carry;
    const word result = static_cast<word>(wide_result);

    f_S = ((result & 0x8000) != 0);
    f_3 = ((result & 0x0800) != 0);
    f_5 = ((result & 0x2000) != 0);
    f_Z = (result == 0);
    f_C = ((wide_result & 0x10000) != 0);
    f_PV = (((a ^ b) & (a ^ result) & 0x8000) != 0);
    f_H = ((a & 0x0fff) < ((b & 0x0fff) + carry));
    f_N = true;
    return result;
}

void Z80::set_BC(word nn) {
    reg_B = high_byte(nn);
    reg_C = low_byte(nn);
}

word Z80::get_BC() {
    return make_word(reg_B, reg_C);
}

byte Z80::sla(byte value) {
    const bool carry = (value & 0x80) != 0;
    const byte result = static_cast<byte>(value << 1);

    f_S = ((result & F_S) != 0);
    f_3 = ((result & F_3) != 0);
    f_5 = ((result & F_5) != 0);
    f_Z = (result == 0);
    f_PV = parity[result];
    f_H = 0;
    f_N = 0;
    f_C = carry;

    return result;
}

byte Z80::sll(byte value) {
    const bool carry = (value & 0x80) != 0;
    const byte result = static_cast<byte>((value << 1) | 0x01);

    f_S = ((result & F_S) != 0);
    f_3 = ((result & F_3) != 0);
    f_5 = ((result & F_5) != 0);
    f_Z = (result == 0);
    f_PV = parity[result];
    f_H = 0;
    f_N = 0;
    f_C = carry;

    return result;
}

byte Z80::sra(byte value) {
    const bool carry = (value & 0x01) != 0;
    const byte result = static_cast<byte>((value >> 1) | (value & 0x80));

    f_S = ((result & F_S) != 0);
    f_3 = ((result & F_3) != 0);
    f_5 = ((result & F_5) != 0);
    f_Z = (result == 0);
    f_PV = parity[result];
    f_H = 0;
    f_N = 0;
    f_C = carry;

    return result;
}

byte Z80::srl(byte value) {
    const bool carry = (value & 0x01) != 0;
    const byte result = static_cast<byte>(value >> 1);

    f_S = ((result & F_S) != 0);
    f_3 = ((result & F_3) != 0);
    f_5 = ((result & F_5) != 0);
    f_Z = (result == 0);
    f_PV = parity[result];
    f_H = 0;
    f_N = 0;
    f_C = carry;

    return result;
}

void Z80::xor_a(byte value) {
    reg_A ^= value;
    f_S = ((reg_A & F_S) != 0);
    f_3 = ((reg_A & F_3) != 0);
    f_5 = ((reg_A & F_5) != 0);
    f_Z = (reg_A == 0);
    f_PV = parity[reg_A];
    f_H = 0;
    f_N = 0;
    f_C = 0;
}

void Z80::exx() {
    word t;

    t = reg_HL;
    reg_HL = reg_HL_;
    reg_HL_ = t;

    t = reg_DE;
    reg_DE = reg_DE_;
    reg_DE_ = t;

    t = get_BC();
    set_BC(reg_BC_);
    reg_BC_ = t;
}

void Z80::ld_a_i() {
    f_S = ((int_I & F_S) != 0);
    f_3 = ((int_I & F_3) != 0);
    f_5 = ((int_I & F_5) != 0);
    f_Z = (int_I == 0);
    f_PV = int_IFF2;
    f_H = 0;
    f_N = 0;
    reg_A = int_I;
}

void Z80::ld_a_r() {
    refresh_counter = (refresh_counter & 0x7f);
    reg_A = ((refresh_latch & 0x80) | refresh_counter);
    f_S = ((reg_A & F_S) != 0);
    f_3 = ((reg_A & F_3) != 0);
    f_5 = ((reg_A & F_5) != 0);
    f_Z = (reg_A == 0);
    f_PV = int_IFF2;
    f_H = 0;
    f_N = 0;
}

void Z80::neg_a() {
    const byte value = reg_A;
    reg_A = 0;
    sub_a(value);
}

void Z80::rld_a() {
    const byte memory_value = memory.read_cpu_byte(reg_HL);
    const byte result = static_cast<byte>((reg_A & 0xf0) | (memory_value >> 4));
    const byte rotated_memory = static_cast<byte>((memory_value << 4) | (reg_A & 0x0f));

    memory.write_cpu_byte(reg_HL, rotated_memory);
    f_S = ((result & F_S) != 0);
    f_3 = ((result & F_3) != 0);
    f_5 = ((result & F_5) != 0);
    f_Z = (result == 0);
    //f_PV = int_IFF2;  // fix
    f_PV = parity[result];
    f_H = 0;
    f_N = 0;
    reg_A = result;
}

void Z80::set_index_high_byte(byte value) {
    index_register_value = static_cast<word>((static_cast<word>(value) << 8) | (index_register_value & 0x00ff));
}

void Z80::set_index_low_byte(byte value) {
    index_register_value = static_cast<word>((index_register_value & 0xff00) | value);
}

byte Z80::in_bc() {
    const byte result = in_handler(get_BC());

    f_S = ((result & F_S) != 0);
    f_3 = ((result & F_3) != 0);
    f_5 = ((result & F_5) != 0);
    f_Z = (result == 0);
    f_PV = parity[result];
    f_H = 0;
    f_N = 0;

    return result;
}

byte Z80::inc_8(byte b) {
    const byte result = static_cast<byte>(b + 1);

    f_PV = (b == 0x7f);
    f_H = ((((b & 0x0f) + 1) & F_H) != 0);

    f_S = ((result & F_S) != 0);
    f_3 = ((result & F_3) != 0);
    f_5 = ((result & F_5) != 0);
    f_Z = (result == 0);
    f_N = 0;

    return result;
}

byte Z80::dec_8(byte b) {
    const byte result = static_cast<byte>(b - 1);

    f_PV = (b == 0x80);
    f_H = ((((b & 0x0f) - 1) & F_H) != 0);

    f_S = ((result & F_S) != 0);
    f_3 = ((result & F_3) != 0);
    f_5 = ((result & F_5) != 0);
    f_Z = (result == 0);
    f_N = true;

    return result;
}

void Z80::or_a(byte value) {
    reg_A |= value;
    f_S = ((reg_A & F_S) !=0);
    f_3 = ((reg_A & F_3) !=0);
    f_5 = ((reg_A & F_5) !=0);
    f_Z = (reg_A == 0);
    f_PV = parity[reg_A];
    f_H = 0;
    f_N = 0;
    f_C = 0;
}

void Z80::service_maskable_interrupt() {
    if (int_IFF1) {
        refresh_counter++;
        interrupt_pending = 0;
        int_IFF1 = 0;
        int_IFF2 = 0;

        gatearray.sl_count &= 31;

        if (halted) {
            halted = 0;
            reg_PC++;
        }

        reg_SP -= 2;
        memory.write_cpu_word(reg_SP, reg_PC);

        switch (int_IM) {
            case 0:
            case 1:
                reg_PC = 56;
                switch (irq_timing_adjustment) {
                    case 1:
                        t_states = 16;
                        break;

                    case 2:
                        t_states = 64;
                        break;

                    default:
                        t_states = 20;
                        break;
                }
                break;

            case 2:
                reg_PC = make_word(int_I, 0xff);
                reg_PC = memory.read_cpu_word(reg_PC);
                if (irq_timing_adjustment == 1) {
                    t_states = 24;
                } else {
                    t_states = 28;
                }
                break;
        }
        update_states(t_states);
    }
}
