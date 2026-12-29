#ifndef _Z80_HPP_
#define _Z80_HPP_

#include "Memory.hpp"
#include "Debugger.hpp"
#include "GateArray.hpp"

#include <array>

class Z80 {
    friend class CRTC;

private:
    Z80(const Z80&);
    Z80& operator=(const Z80&);

public:
    enum class OutputCycle { Register, Block, Immediate };

    Z80(Memory& memory, Debugger& debugger, GateArray& gatearray);

protected:
    void reset();
    void set_AF(word v);
    word get_AF();
    void set_F(byte b);
    byte get_F();
    void set_BC(word nn);
    word get_BC();

    void execute();
    virtual byte block_out_handler(int elapsed_t_states) {
        update_states(elapsed_t_states);
        t_states = 4;
        const byte next_b = decrement_byte(reg_B);
        reg_B = next_b;
        timed_out_handler(get_BC(), memory.read_cpu_byte(reg_HL), OutputCycle::Block);
        return next_b;
    }

private:
    struct OpcodeTimingTable {
        byte entries[256];
    };

    static constexpr OpcodeTimingTable make_timing_table(byte (*t_states_for)(byte));
    static const OpcodeTimingTable base_opcode_t_states;
    static const OpcodeTimingTable cb_opcode_t_states;
    static const OpcodeTimingTable ed_opcode_t_states;
    static const OpcodeTimingTable indexed_opcode_t_states;
    static const OpcodeTimingTable indexed_cb_opcode_t_states;
    static const OpcodeTimingTable extra_opcode_t_states;

    Memory& memory;
    Debugger& debugger;
    GateArray& gatearray;

protected:
    byte reg_A;
    word reg_HL;
    byte reg_B;
    byte reg_C;
    word reg_DE;
    word reg_AF_;
    word reg_HL_;
    word reg_BC_;
    word reg_DE_;
    word reg_IX;
    word reg_IY;
    // Working value of the index register selected by the last DD/FD prefix.
    word index_register_value;
    word reg_SP;
    word reg_PC;
    bool f_S;
    bool f_Z;
    bool f_5;
    bool f_H;
    bool f_3;
    bool f_PV;
    bool f_N;
    bool f_C;

    byte int_I;
    // R takes bit 7 from the last write and bits 0–6 from the refresh counter.
    byte refresh_latch;
    byte refresh_counter;
    int int_IFF1;
    int int_IFF2;
    byte int_IM;
    int interrupt_pending;
    int halted;
    byte ei_counter;
    dword t_states;
    byte irq_timing_adjustment;

private:
    static const int F_C = 1;
    static const int F_N = 2;
    static const int F_PV = 4;
    static const int F_3 = 8;
    static const int F_H = 16;
    static const int F_5 = 32;
    static const int F_Z = 64;
    static const int F_S = 128;

    static const std::array<byte, 256> parity;

    static constexpr byte high_byte(word value) {
        return static_cast<byte>(value >> 8);
    }

    static constexpr byte low_byte(word value) {
        return static_cast<byte>(value);
    }

    static constexpr word make_word(byte high, byte low) {
        return static_cast<word>((static_cast<word>(high) << 8) | low);
    }

    static constexpr word add_displacement(word address, byte displacement) {
        return static_cast<word>(address + static_cast<std::int8_t>(displacement));
    }

    void adc_a(byte b);
    word adc_16(word a, word b);
    void add_a(byte b);
    word add_16(word a, word b);
    void and_a(byte value);
    void bit(byte mask, byte value);

    static constexpr byte bit_res(byte mask, byte value) {
        return static_cast<byte>(value & static_cast<byte>(~mask));
    }
    static constexpr byte bit_set(byte mask, byte value) {
        return static_cast<byte>(value | mask);
    }

    void cp_a(byte b);
    void cpl_a();
    void sub_a(byte b);
    void daa_a();
    void ex_af_af();
    byte rlc(byte value);

    byte fetch_opcode() {
        // The caller accounts for M1 refresh, including the non-M1 indexed CB opcode.
        return memory.read_byte(reg_PC++);
    }

    byte read_pc_byte() {
        // Immediate and displacement reads do not increment refresh.
        return memory.read_byte(reg_PC++);
    }

    byte peek_pc_byte() { return memory.read_byte(reg_PC); }
    word peek_pc_word() { return memory.read_word(reg_PC); }

    void set_D(byte value);
    void set_E(byte value);
    void set_H(byte value);
    void set_L(byte value);
    void rrc_a();
    byte rl(byte value);
    void rl_a();
    void rlc_a();
    byte rr(byte value);
    void rr_a();
    byte rrc(byte value);
    void rrd_a();
    void sbc_a(byte b);
    word sbc_16(word a, word b);

    word read_pc_word() {
        word w = peek_pc_word();
        reg_PC += 2;

        return w;
    }

    byte sla(byte value);
    byte sll(byte value);
    byte sra(byte value);
    byte srl(byte value);
    void xor_a(byte value);
    void exx();

    word read_indexed_address() {
        return add_displacement(index_register_value, read_pc_byte());
    }

    void ld_a_i();
    void ld_a_r();
    void neg_a();
    void rld_a();
    void set_index_high_byte(byte value);
    void set_index_low_byte(byte value);
    byte in_bc();
    byte inc_8(byte b);
    byte dec_8(byte b);

    word pop_word() {
        word w = memory.read_cpu_word(reg_SP);
        reg_SP += 2;

        return w;
    }

    static constexpr byte decrement_byte(byte value) {
        return static_cast<byte>(value - 1);
    }

    void or_a(byte value);
    void service_maskable_interrupt();

    void restart(word vector) {
        reg_SP -= 2;
        memory.write_cpu_word(reg_SP, reg_PC);
        reg_PC = vector;
    }

    void jump_relative_if(bool taken, byte opcode) {
        if (taken) {
            debugger._jpjr = true;
            const byte displacement = read_pc_byte();
            reg_PC = add_displacement(reg_PC, displacement);
            t_states += extra_opcode_t_states.entries[opcode];
        } else {
            reg_PC++;
        }
    }

    void jump_absolute() {
        debugger._jpjr = true;
        reg_PC = read_pc_word();
    }

    void return_from_call() {
        debugger._ret = true;
        reg_PC = memory.read_cpu_word(reg_SP);
        reg_SP += 2;
    }

    void return_from_call_if(bool taken, byte opcode) {
        if (taken) {
            return_from_call();
            t_states += extra_opcode_t_states.entries[opcode];
        } else {
            irq_timing_adjustment = 1;
        }
    }

    void call_absolute() {
        // The stack write precedes the operand read, including when the addresses overlap.
        reg_SP -= 2;
        memory.write_cpu_word(reg_SP, static_cast<word>(reg_PC + 2));
        reg_PC = read_pc_word();
    }

    void call_absolute_if(bool taken, byte opcode) {
        if (taken) {
            call_absolute();
            t_states += extra_opcode_t_states.entries[opcode];
        } else {
            reg_PC += 2;
        }
    }

    enum class IndexedCbTarget { B, C, D, E, H, L, Memory, A };

    template<IndexedCbTarget Target>
    void write_indexed_cb_result(word address, byte value);

    // located in additional cpp files
    void execute_cb();
    void execute_ed();
    void execute_indexed_cb(byte opcode, word address);
    void execute_indexed(word& index_register);

    virtual byte in_handler(word address) = 0;
    virtual byte block_in_handler(word address, int elapsed_t_states) {
        update_states(elapsed_t_states);
        return in_handler(address);
    }
    virtual void out_handler(word address, byte value) = 0;
    virtual void timed_out_handler(word address, byte value, OutputCycle) { out_handler(address, value); }
    virtual void update_states(int t_states) = 0;
};

#endif
