#include "Z80.hpp"

void Z80::execute_ed() {
    byte count;
    byte c, b;

    refresh_counter++;
    const byte opcode = fetch_opcode();
    t_states += ed_opcode_t_states.entries[opcode];

    const auto read_register_port = [this] {
        update_states(t_states);
        t_states = 0;
        return in_bc();
    };
    const auto write_register_port = [this](auto value) {
        // Read the source register after advancing to the I/O phase.
        update_states(t_states);
        t_states = 4;
        timed_out_handler(get_BC(), value(), OutputCycle::Register);
    };

    switch (opcode) {
        case 64: //IN B,(c)
            reg_B = read_register_port();
            break;
        case 72: //IN C,(c)
            reg_C = read_register_port();
            break;
        case 80: //IN D,(c)
            set_D(read_register_port());
            break;
        case 88: //IN E,(c)
            set_E(read_register_port());
            break;
        case 96: //IN H,(c)
            set_H(read_register_port());
            break;
        case 104:  //IN L,(c)
            set_L(read_register_port());
            break;
        case 112:  //IN (c)
            read_register_port();
            break;
        case 120:  //IN A,(c)
            reg_A = read_register_port();
            break;
        case 65: //OUT (c),B
            write_register_port([this] { return reg_B; });
            break;
        case 73: //OUT (c),C
            write_register_port([this] { return reg_C; });
            break;
        case 81: //OUT (c),D
            write_register_port([this] { return high_byte(reg_DE); });
            break;
        case 89: //OUT (c),E
            write_register_port([this] { return low_byte(reg_DE); });
            break;
        case 97: //OUT (c),H
            write_register_port([this] { return high_byte(reg_HL); });
            break;
        case 105:  //OUT (c),L
            write_register_port([this] { return low_byte(reg_HL); });
            break;
        case 113:  //OUT (c),0
            write_register_port([] { return byte{0}; });
            break;
        case 121:  //OUT (c),A
            write_register_port([this] { return reg_A; });
            break;
        case 66:   //SBC HL,BC
            reg_HL = sbc_16(reg_HL, get_BC());
            break;
        case 74:   //ADC HL,BC
            reg_HL = adc_16(reg_HL, get_BC());
            break;
        case 82:   //SBC HL,DE
            reg_HL = sbc_16(reg_HL, reg_DE);
            break;
        case 90: //ADC HL,DE
            reg_HL = adc_16(reg_HL, reg_DE);
            break;
        case 98: //SBC HL,HL
            reg_HL = sbc_16(reg_HL, reg_HL);
            break;
        case 106:  //ADC HL,HL
            reg_HL = adc_16(reg_HL, reg_HL);
            break;
        case 114:  //SBC HL,SP
            reg_HL = sbc_16(reg_HL, reg_SP);
            break;
        case 122:  //ADC HL,SP
            reg_HL = adc_16(reg_HL, reg_SP);
            break;
        case 67:   //LD (nn),BC
            memory.write_cpu_word(read_pc_word(), get_BC());
            break;
        case 75:   //LD BC,(nn)
            set_BC(memory.read_cpu_word(read_pc_word()));
            break;
        case 83:   //LD (nn),DE
            memory.write_cpu_word(read_pc_word(), reg_DE);
            break;
        case 91:   //LD DE,(nn)
            reg_DE = memory.read_cpu_word(read_pc_word());
            break;
        case 99:   //LD (nn),HL
            memory.write_cpu_word(read_pc_word(), reg_HL);
            break;
        case 107:  //LD HL,(nn)
            reg_HL = memory.read_cpu_word(read_pc_word());
            break;
        case 115:  //LD (nn),SP
            memory.write_cpu_word(read_pc_word(), reg_SP);
            break;
        case 123:  //LD SP,(nn)
            reg_SP = memory.read_cpu_word(read_pc_word());
            break;
        case 68:
        case 76:
        case 84:
        case 92:
        case 100:
        case 108:
        case 116:
        case 124: //NEG
            neg_a();
            break;
        case 69:
        case 85:
        case 101:
        case 117: // RETn
            debugger._ret = true;
            int_IFF1 = int_IFF2;
            reg_PC = (memory.read_cpu_word(reg_SP));
            reg_SP += 2;
            break;
        case 77:
        case 93:
        case 109:
        case 125: //RETI
            // TOCHECK: according to the official Z80 docs, IFF2 does not get
            //          copied to IFF1 for RETI - but in a real Z80 it does
            debugger._ret = true;
            int_IFF1 = int_IFF2;
            reg_PC = (memory.read_cpu_word(reg_SP));
            reg_SP += 2;
            break;
        case 70:
        case 78:
        case 102:
        case 110: //IM 0
            int_IM = 0;
            irq_timing_adjustment = 2;
            break;
        case 86:
        case 118:  //IM 1
            int_IM = 1;
            break;
        case 94:
        case 126:  //IM 2
            int_IM = 2;
            break;
        case 71: //LD I,A
            int_I = reg_A;
            irq_timing_adjustment = 1;
            break;
        case 79: //LD R,A
            refresh_latch = reg_A;
            refresh_counter = refresh_latch;
            irq_timing_adjustment = 1;
            break;
        case 87: //LD A,I
            ld_a_i();
            irq_timing_adjustment = 1;
            break;
        case 95: //LD A,R
            ld_a_r();
            irq_timing_adjustment = 1;
            break;
        case 103:  //RRD
            rrd_a();
            break;
        case 111:  //RLD
            rld_a();
            break;
        case 160:  //LDI
            memory.write_cpu_byte(reg_DE, memory.read_cpu_byte(reg_HL));
            reg_DE++;
            reg_HL++;
            set_BC(static_cast<word>(get_BC() - 1));
            f_PV = (get_BC() != 0);
            f_H = 0;
            f_N = 0;
            irq_timing_adjustment = 1;
            break;
        case 161:  //CPI
            c = f_C;
            cp_a(memory.read_cpu_byte(reg_HL));
            reg_HL++;
            set_BC(static_cast<word>(get_BC() - 1));
            f_PV = (get_BC() != 0);
            f_C = c;
            break;
        case 162:  //INI
            memory.write_cpu_byte(reg_HL, block_in_handler(get_BC(), t_states));
            t_states = 0;
            b = decrement_byte(reg_B);
            reg_B = b;
            reg_HL++;
            f_Z = (b == 0);
            f_N = true;
            break;
        case 163:  //OUTI
            b = block_out_handler(t_states);
            reg_HL++;
            f_Z = (b == 0);
            f_N = true;
            break;
        case 168:  //LDD
            memory.write_cpu_byte(reg_DE, memory.read_cpu_byte(reg_HL));
            reg_DE--;
            reg_HL--;
            set_BC(static_cast<word>(get_BC() - 1));
            f_PV = (get_BC() != 0);
            f_H = 0;
            f_N = 0;
            irq_timing_adjustment = 1;
            break;
        case 169:  //CPD
            c = f_C;
            cp_a(memory.read_cpu_byte(reg_HL));
            reg_HL--;
            set_BC(static_cast<word>(get_BC() - 1));
            f_PV = (get_BC() != 0);
            f_C = c;
            break;
        case 170:  //IND
            memory.write_cpu_byte(reg_HL, block_in_handler(get_BC(), t_states));
            t_states = 0;
            b = decrement_byte(reg_B);
            reg_B = b;
            reg_HL--;
            f_Z = (b == 0);
            f_N = true;
            break;
        case 171:  //OUTD
            count = block_out_handler(t_states);
            reg_HL--;
            f_Z = (count == 0);
            f_N = true;
            break;
        case 176:  //LDIR
            b = memory.read_cpu_byte(reg_HL);
            memory.write_cpu_byte(reg_DE,b);
            reg_HL++;
            reg_DE++;
            set_BC(get_BC() - 1);
            f_H = 0;
            f_N = 0;
            f_3 = ((b & F_3) != 0);
            f_5 = ((b & F_5) != 0);
            if (get_BC() != 0) {
                reg_PC -= 2;
                f_PV = true;
                t_states += extra_opcode_t_states.entries[opcode];
            } else {
                f_PV = 0;
            }
            irq_timing_adjustment = 1;
            break;
        case 177:  //CPIR
            c = f_C;
            b = memory.read_cpu_byte(reg_HL);
            cp_a(b);
            reg_HL++;
            set_BC(static_cast<word>(get_BC() - 1));
            f_C = c;
            f_3 = ((b & F_3) != 0);
            f_5 = ((b & F_5) != 0);
            c = (get_BC() != 0);
            f_PV = c;
            if ((f_PV) && (!f_Z)) {
                reg_PC -= 2;
                t_states += extra_opcode_t_states.entries[opcode];
                irq_timing_adjustment = 1;
            }
            break;
        case 178:  //INIR
            memory.write_cpu_byte(reg_HL, block_in_handler(get_BC(), t_states));
            t_states = 0;
            b = decrement_byte(reg_B);
            reg_B = b;
            reg_HL++;
            f_Z = true;
            f_N = true;
            if (b) {
                reg_PC -= 2;
                t_states += extra_opcode_t_states.entries[opcode];
            }
            break;
        case 179:  //OTIR
            b = block_out_handler(t_states);
            reg_HL++;
            f_Z = true;
            f_N = true;
            if (b) {
                reg_PC -= 2;
                t_states += extra_opcode_t_states.entries[opcode];
            }
            break;
        case 184:  //LDDR
            b = memory.read_cpu_byte(reg_HL);
            memory.write_cpu_byte(reg_DE,b);
            reg_HL--;
            reg_DE--;
            set_BC(get_BC() - 1);
            f_H = 0;
            f_N = 0;
            f_3 = ((b & F_3) != 0);
            f_5 = ((b & F_5) != 0);
            if (get_BC() != 0) {
                reg_PC -= 2;
                f_PV = true;
                t_states += extra_opcode_t_states.entries[opcode];
            } else {
                f_PV = 0;
            }
            irq_timing_adjustment = 1;
            break;
        case 185:  //CPDR
            c = f_C;
            b = memory.read_cpu_byte(reg_HL);
            cp_a(b);
            reg_HL--;
            set_BC(static_cast<word>(get_BC() - 1));
            f_C = c;
            f_PV = (get_BC() != 0);
            f_3 = ((b & F_3) != 0);
            f_5 = ((b & F_5) != 0);
            if ((f_PV) && (!f_Z)) {
                reg_PC -= 2;
                t_states += extra_opcode_t_states.entries[opcode];
                irq_timing_adjustment = 1;
                }
            break;
        case 186:  //INDR
            memory.write_cpu_byte(reg_HL, block_in_handler(get_BC(), t_states));
            t_states = 0;
            b = decrement_byte(reg_B);
            reg_B = b;
            reg_HL--;
            f_Z = true;
            f_N = true;
            if (b) {
                reg_PC -= 2;
                t_states += extra_opcode_t_states.entries[opcode];
            }
            break;
        case 187:  //OTDR
            b = block_out_handler(t_states);
            reg_HL--;
            f_Z = true;
            f_N = true;
            if (b) {
                reg_PC -= 2;
                t_states += extra_opcode_t_states.entries[opcode];
            }
            break;
    }
}
