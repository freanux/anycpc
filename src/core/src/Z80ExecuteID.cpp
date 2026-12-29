#include "Z80.hpp"

// IX in the opcode comments also denotes IY when the last prefix is FD.
void Z80::execute_indexed(word& index_register) {
    word temporary;
    byte cb_opcode, displacement;
    word* active_index_register = &index_register;

    index_register_value = *active_index_register;

    byte opcode;
    do {
        // Each repeated DD/FD prefix is a separate M1 fetch. The last prefix
        // selects the index register used by the eventual opcode.
        debugger._jpjr = 0;
        debugger._ret = 0;
        debugger.set_walkpoint(reg_PC);

        refresh_counter++;
        opcode = fetch_opcode();
        t_states += indexed_opcode_t_states.entries[opcode];

        if (opcode == 221) {
            active_index_register = &reg_IX;
            index_register_value = reg_IX;
        } else if (opcode == 253) {
            active_index_register = &reg_IY;
            index_register_value = reg_IY;
        }
    } while (opcode == 221 || opcode == 253);

    switch (opcode) {
        case 0:  //NOP
            break;
        case 8:  //EX AF,AF'
            ex_af_af();
            break;
        case 16: //DJNZ dis
            reg_B = decrement_byte(reg_B);
            if (reg_B)  {
                displacement = read_pc_byte();
                reg_PC = add_displacement(reg_PC, displacement);
                t_states += extra_opcode_t_states.entries[opcode];
            } else {
                reg_PC++;;
            }
            break;
        case 24: //JR dis
            debugger._jpjr = true;
            displacement = read_pc_byte();
            reg_PC = add_displacement(reg_PC, displacement);
            break;
        case 32: //JR NZ dis
            jump_relative_if(!f_Z, opcode);
            break;
        case 40: //JR Z dis
            jump_relative_if(f_Z, opcode);
            break;
        case 48: //JR NC dis
            jump_relative_if(!f_C, opcode);
            break;
        case 56: //JR C dis
            jump_relative_if(f_C, opcode);
            break;
        case 1:  //LD BC,nn
            set_BC(read_pc_word());
            break;
        case 9:  //ADD IX,BC
            index_register_value = add_16(index_register_value, get_BC());
            break;
        case 17: //LD DE,nn
            reg_DE = read_pc_word();
            break;
        case 25: //ADD IX,DE
            index_register_value = add_16(index_register_value, reg_DE);
            break;
        case 33: //LD IX,nn
            index_register_value = read_pc_word();
            break;
        case 41: //ADD IX,IX
            temporary = index_register_value;
            index_register_value = add_16(temporary, temporary);
            break;
        case 49: //LD SP,nn
            reg_SP = read_pc_word();
            break;
        case 57: //ADD IX,SP
            index_register_value = add_16(index_register_value, reg_SP);
            break;
        case 2:  //LD (BC),A
            memory.write_cpu_byte(get_BC(), reg_A);
            break;
        case 10: //LD A,(BC)
            reg_A = memory.read_cpu_byte(get_BC());
            break;
        case 18: //LD (DE),A
            memory.write_cpu_byte(reg_DE, reg_A);
            break;
        case 26: //LD A,(DE)
            reg_A = memory.read_cpu_byte(reg_DE);
            break;
        case 34: //LD (nn),IX
            memory.write_cpu_word(read_pc_word(), index_register_value);
            break;
        case 42: //LD IX,(nn)
            index_register_value = memory.read_cpu_word(read_pc_word());
            break;
        case 50: //LD (nn),A
            memory.write_cpu_byte(read_pc_word(), reg_A);
            break;
        case 58: //LD A,(nn)
            reg_A = memory.read_cpu_byte(read_pc_word());
            break;
        case 3:  //INC BC
            set_BC(static_cast<word>(get_BC() + 1));
            irq_timing_adjustment = 1;
            break;
        case 11: //DEC BC
            set_BC(static_cast<word>(get_BC() - 1));
            irq_timing_adjustment = 1;
            break;
        case 19: //INC DE
            reg_DE++;
            irq_timing_adjustment = 1;
            break;
        case 27: //DEC DE
            reg_DE--;
            irq_timing_adjustment = 1;
            break;
        case 35: //INC IX
            index_register_value++;
            irq_timing_adjustment = 1;
            break;
        case 43: //DEC IX
            index_register_value--;
            irq_timing_adjustment = 1;
            break;
        case 51: //INC SP
            reg_SP++;
            irq_timing_adjustment = 1;
            break;
        case 59: //DEC SP
            reg_SP--;
            irq_timing_adjustment = 1;
            break;
        case 4:  //INC B
            reg_B = inc_8(reg_B);
            break;
        case 12: //INC C
            reg_C = inc_8(reg_C);
            break;
        case 20: //INC D
            set_D(inc_8(high_byte(reg_DE)));
            break;
        case 28: //INC E
            set_E(inc_8(low_byte(reg_DE)));
            break;
        case 36: //INC IXH
            set_index_high_byte(inc_8(high_byte(index_register_value)));
            break;
        case 44: //INC IXL
            set_index_low_byte(inc_8(low_byte(index_register_value)));
            break;
        case 52: //INC (IX+d)
            temporary = read_indexed_address();
            memory.write_cpu_byte(temporary, inc_8(memory.read_cpu_byte(temporary)));
            break;
        case 60: //INC A
            reg_A = inc_8(reg_A);
            break;
        case 5:  //DEC B
            reg_B = dec_8(reg_B);
            break;
        case 13: //DEC C
            reg_C = dec_8(reg_C);
            break;
        case 21: //DEC D
            set_D(dec_8(high_byte(reg_DE)));
            break;
        case 29: //DEC E
            set_E(dec_8(low_byte(reg_DE)));
            break;
        case 37: //DEC IXH
            set_index_high_byte(dec_8(high_byte(index_register_value)));
            break;
        case 45: //DEC IXL
            set_index_low_byte(dec_8(low_byte(index_register_value)));
            break;
        case 53: //DEC (IX+d)
            temporary = read_indexed_address();
            memory.write_cpu_byte(temporary, dec_8(memory.read_cpu_byte(temporary)));
            break;
        case 61: //DEC A
            reg_A = dec_8(reg_A);
            break;
        case 6 : //LD B,n
            reg_B = peek_pc_byte();
            reg_PC++;
            break;
        case 14: //LD C,n
            reg_C = peek_pc_byte();
            reg_PC++;
            break;
        case 22: //LD D,n
            set_D(read_pc_byte());
            break;
        case 30: //LD E,n
            set_E(read_pc_byte());
            break;
        case 38: //LD IXH,n
            set_index_high_byte(read_pc_byte());
            break;
        case 46: //LD IXL,n
            set_index_low_byte(read_pc_byte());
            break;
        case 54: //LD (IX+d),n
            temporary = read_indexed_address();
            memory.write_cpu_byte(temporary, read_pc_byte());
            break;
        case 62: //LD A,n
            reg_A = peek_pc_byte();
            reg_PC++;
            break;
        case 7 : //LCA
            rlc_a();
            break;
        case 15: //RRCA
            rrc_a();
            break;
        case 23: //RLA
            rl_a();
            break;
        case 31: //RRA
            rr_a();
            break;
        case 39: //DAA
            daa_a();
            break;
        case 47: //CPL
            cpl_a();
            break;
        case 55: //SCF
            f_3 = ((reg_A & F_3) != 0);
            f_5 = ((reg_A & F_5) != 0);
            f_N = 0;
            f_H = 0;
            f_C = true;
            break;
        case 63: //CCF
            f_3 = ((reg_A & F_3) != 0);
            f_5 = ((reg_A & F_5) != 0);
            f_H = f_C;
            f_N = 0;
            f_C = !f_C;
            break;
        case 64: //LD B,B
            break;
        case 65: //LD B,C
            reg_B = reg_C;
            break;
        case 66: //LD B,D
            reg_B = high_byte(reg_DE);
            break;
        case 67: //LD B,E
            reg_B = low_byte(reg_DE);
            break;
        case 68: //LD B,IXH
            reg_B = high_byte(index_register_value);
            break;
        case 69: //LD B,IXL
            reg_B = low_byte(index_register_value);
            break;
        case 70: //LD B,(IX+d)
            reg_B = memory.read_cpu_byte(read_indexed_address());
            break;
        case 71: //LD B,A
            reg_B = reg_A;
            break;
        case 72: //LD C,B
            reg_C = reg_B;
            break;
        case 73: //LD C,C
            break;
        case 74: //LD C,D
            reg_C = high_byte(reg_DE);
            break;
        case 75: //LD C,E
            reg_C = low_byte(reg_DE);
            break;
        case 76: //LD C,IXH
            reg_C = high_byte(index_register_value);
            break;
        case 77: //LD C,IXL
            reg_C = low_byte(index_register_value);
            break;
        case 78: //LD C,(IX+d)
            reg_C = memory.read_cpu_byte(read_indexed_address());
            break;
        case 79: //LD C,A
            reg_C = reg_A;
            break;
        case 80: //LD D,B
            set_D(reg_B);
            break;
        case 81: //LD D,C
            set_D(reg_C);
            break;
        case 82: //LD D,D
            break;
        case 83: //LD D,E
            set_D(low_byte(reg_DE));
            break;
        case 84: //LD D,IXH
            set_D(high_byte(index_register_value));
            break;
        case 85: //LD D,IXL
            set_D(low_byte(index_register_value));
            break;
        case 86: //LD D,(IX+d)
            set_D(memory.read_cpu_byte(read_indexed_address()));
            break;
        case 87: //LD D,A
            set_D(reg_A);
            break;
        case 88: //LD E,B
            set_E(reg_B);
            break;
        case 89: //LD E,C
            set_E(reg_C);
            break;
        case 90: //LD E,D
            set_E(high_byte(reg_DE));
            break;
        case 91: //LD E,E
            break;
        case 92: //LD E,IXH
            set_E(high_byte(index_register_value));
            break;
        case 93: //LD E,IXL
            set_E(low_byte(index_register_value));
            break;
        case 94: //LD E,(IX+d)
            set_E(memory.read_cpu_byte(read_indexed_address()));
            break;
        case 95: //LD E,A
            set_E(reg_A);
            break;
        case 96: //LD IXH,B
            set_index_high_byte(reg_B);
            break;
        case 97: //LD IXH,C
            set_index_high_byte(reg_C);
            break;
        case 98: //LD IXH,D
            set_index_high_byte(high_byte(reg_DE));
            break;
        case 99: //LD IXH,E
            set_index_high_byte(low_byte(reg_DE));
            break;
        case 100:  //LD IXH,IXH
            break;
        case 101:  //LD IXH,IXL
            set_index_high_byte(low_byte(index_register_value));
            break;
        case 102:  //LD H,(IX+d)
            set_H(memory.read_cpu_byte(read_indexed_address()));
            break;
        case 103:  //LD IXH,A
            set_index_high_byte(reg_A);
            break;
        case 104:  //LD IXL,B
            set_index_low_byte(reg_B);
            break;
        case 105:  //LD IXL,C
            set_index_low_byte(reg_C);
            break;
        case 106:  //LD IXL,D
            set_index_low_byte(high_byte(reg_DE));
            break;
        case 107:  //LD IXL,E
            set_index_low_byte(low_byte(reg_DE));
            break;
        case 108:  //LD IXL,IXH
            set_index_low_byte(high_byte(index_register_value));
            break;
        case 109:  //LD IXL,IXL
            break;
        case 110:  //LD L,(IX+d)
            set_L(memory.read_cpu_byte(read_indexed_address()));
            break;
        case 111:  //LD IXL,A
            set_index_low_byte(reg_A);
            break;
        case 112:  //LD (IX+d),B
            memory.write_cpu_byte(read_indexed_address(), reg_B);
            break;
        case 113:  //LD (IX+d),C
            memory.write_cpu_byte(read_indexed_address(), reg_C);
            break;
        case 114:  //LD (IX+d),D
            memory.write_cpu_byte(read_indexed_address(), high_byte(reg_DE));
            break;
        case 115:  //LD (IX+d),E
            memory.write_cpu_byte(read_indexed_address(), low_byte(reg_DE));
            break;
        case 116:  //LD (IX+d),H
            memory.write_cpu_byte(read_indexed_address(), high_byte(reg_HL));
            break;
        case 117:  //LD (IX+d),L
            memory.write_cpu_byte(read_indexed_address(), low_byte(reg_HL));
            break;
        case 118:  //HALT
            halted = true;
            reg_PC--;
            break;
        case 119:  //LD (IX+d),A
            memory.write_cpu_byte(read_indexed_address(), reg_A);
            break;
        case 120:  //LD A,B
            reg_A = reg_B;
            break;
        case 121:  //LD A,C
            reg_A = reg_C;
            break;
        case 122:  //LD A,D
            reg_A = high_byte(reg_DE);
            break;
        case 123:  //LD A,E
            reg_A = low_byte(reg_DE);
            break;
        case 124:  //LD A,IXH
            reg_A = high_byte(index_register_value);
            break;
        case 125:  //LD A,IXL
            reg_A = low_byte(index_register_value);
            break;
        case 126:  //LD A,(IX+d)
            reg_A = memory.read_cpu_byte(read_indexed_address());
            break;
        case 127:  //LD A,A
            break;
        case 128:  //ADD A,B
            add_a(reg_B);
            break;
        case 129:  //ADD A,C
            add_a(reg_C);
            break;
        case 130:  //ADD A,D
            add_a(high_byte(reg_DE));
            break;
        case 131:  //ADD A,E
            add_a(low_byte(reg_DE));
            break;
        case 132:  //ADD A,IXH
            add_a(high_byte(index_register_value));
            break;
        case 133:  //ADD A,IXL
            add_a(low_byte(index_register_value));
            break;
        case 134:  //ADD A,(IX+d)
            add_a(memory.read_cpu_byte(read_indexed_address()));
            break;
        case 135:  //ADD A,A
            add_a(reg_A);
            break;
        case 136:  //ADC A,B
            adc_a(reg_B);
            break;
        case 137:  //ADC A,C
            adc_a(reg_C);
            break;
        case 138:  //ADC A,D
            adc_a(high_byte(reg_DE));
            break;
        case 139:  //ADC A,E
            adc_a(low_byte(reg_DE));
            break;
        case 140:  //ADC A,IXH
            adc_a(high_byte(index_register_value));
            break;
        case 141:  //ADC A,IXL
            adc_a(low_byte(index_register_value));
            break;
        case 142:  //ADC A,(IX+d)
            adc_a(memory.read_cpu_byte(read_indexed_address()));
            break;
        case 143:  //ADC A,A
            adc_a(reg_A);
            break;
        case 144:  //SUB B
            sub_a(reg_B);
            break;
        case 145:  //SUB C
            sub_a(reg_C);
            break;
        case 146:  //SUB D
            sub_a(high_byte(reg_DE));
            break;
        case 147:  //SUB E
            sub_a(low_byte(reg_DE));
            break;
        case 148:  //SUB IXH
            sub_a(high_byte(index_register_value));
            break;
        case 149:  //SUB IXL
            sub_a(low_byte(index_register_value));
            break;
        case 150:  //SUB (IX+d)
            sub_a(memory.read_cpu_byte(read_indexed_address()));
            break;
        case 151:  //SUB A
            sub_a(reg_A);
            break;
        case 152:  //SBC A,B
            sbc_a(reg_B);
            break;
        case 153:  //SBC A,C
            sbc_a(reg_C);
            break;
        case 154:  //SBC A,D
            sbc_a(high_byte(reg_DE));
            break;
        case 155:  //SBC A,E
            sbc_a(low_byte(reg_DE));
            break;
        case 156:  //SBC A,IXH
            sbc_a(high_byte(index_register_value));
            break;
        case 157:  //SBC A,IXL
            sbc_a(low_byte(index_register_value));
            break;
        case 158:  //SBC A,(IX+d)
            sbc_a(memory.read_cpu_byte(read_indexed_address()));
            break;
        case 159:  //SBC A,A
            sbc_a(reg_A);
            break;
        case 160:  //AND B
            and_a(reg_B);
            break;
        case 161:  //AND C
            and_a(reg_C);
            break;
        case 162:  //AND D
            and_a(high_byte(reg_DE));
            break;
        case 163:  //AND E
            and_a(low_byte(reg_DE));
            break;
        case 164:  //AND IXH
            and_a(high_byte(index_register_value));
            break;
        case 165:  //AND IXL
            and_a(low_byte(index_register_value));
            break;
        case 166:  //AND (IX+d)
            and_a(memory.read_cpu_byte(read_indexed_address()));
            break;
        case 167:  //AND A
            and_a(reg_A);
            break;
        case 168:  //XOR B
            xor_a(reg_B);
            break;
        case 169:  //XOR C
            xor_a(reg_C);
            break;
        case 170:  //XOR D
            xor_a(high_byte(reg_DE));
            break;
        case 171:  //XOR E
            xor_a(low_byte(reg_DE));
            break;
        case 172:  //XOR IXH
            xor_a(high_byte(index_register_value));
            break;
        case 173:  //XOR IXL
            xor_a(low_byte(index_register_value));
            break;
        case 174:  //XOR (IX+d)
            xor_a(memory.read_cpu_byte(read_indexed_address()));
            break;
        case 175:  //XOR A
            reg_A = 0;
            f_S = 0;
            f_3 = 0;
            f_5 = 0;
            f_H = 0;
            f_PV = true;
            f_Z = true;
            f_N = 0;
            f_C = 0;
            break;
        case 176:  //OR B
            or_a(reg_B);
            break;
        case 177:  //OR C
            or_a(reg_C);
            break;
        case 178:  //OR D
            or_a(high_byte(reg_DE));
            break;
        case 179:  //OR E
            or_a(low_byte(reg_DE));
            break;
        case 180:  //OR IXH
            or_a(high_byte(index_register_value));
            break;
        case 181:  //OR IXL
            or_a(low_byte(index_register_value));
            break;
        case 182:  //OR (IX+d)
            or_a(memory.read_cpu_byte(read_indexed_address()));
            break;
        case 183:  //OR A
            or_a(reg_A);
            break;
        case 184:  //CP B
            cp_a(reg_B);
            break;
        case 185:  //CP C
            cp_a(reg_C);
            break;
        case 186:  //CP D
            cp_a(high_byte(reg_DE));
            break;
        case 187:  //CP E
            cp_a(low_byte(reg_DE));
            break;
        case 188:  //CP IXH
            cp_a(high_byte(index_register_value));
            break;
        case 189:  //CP IXL
            cp_a(low_byte(index_register_value));
            break;
        case 190:  //CP (IX+d)
            cp_a(memory.read_cpu_byte(read_indexed_address()));
            break;
        case 191:  //CP A
            cp_a(reg_A);
            break;
        case 192:  //RET NZ
            return_from_call_if(!f_Z, opcode);
            break;
        case 200:  //RET Z
            return_from_call_if(f_Z, opcode);
            break;
        case 208:  //RET NC
            return_from_call_if(!f_C, opcode);
            break;
        case 216:  //RET C
            return_from_call_if(f_C, opcode);
            break;
        case 224:  //RET PO
            return_from_call_if(!f_PV, opcode);
            break;
        case 232:  //RET PE
            return_from_call_if(f_PV, opcode);
            break;
        case 240:  //RET P
            return_from_call_if(!f_S, opcode);
            break;
        case 248:  //RET M
            return_from_call_if(f_S, opcode);
            break;
        case 193:  //POP BC
            set_BC(pop_word());
            break;
        case 201:  //RET
            return_from_call();
            break;
        case 209:  //POP DE
            reg_DE = memory.read_cpu_word(reg_SP);
            reg_SP += 2;
            break;
        case 217:  //EXX
            exx();
            break;
        case 225:  //POP IX
            index_register_value = memory.read_cpu_word(reg_SP);
            reg_SP += 2;
            break;
        case 233:  //JP IX
            debugger._jpjr = true;
            reg_PC = index_register_value;
            break;
        case 241:  //POP AF
            set_AF(pop_word());
            break;
        case 249:  //LD SP,IX
            reg_SP = index_register_value;
            irq_timing_adjustment = 1;
            break;
        case 194:  //JP NZ,nn
            if (!f_Z) {
                jump_absolute();
            } else {
                reg_PC += 2;
            }
            break;
        case 202:  //JP Z,nn
            if (f_Z) {
                jump_absolute();
            } else {
                reg_PC += 2;
            }
            break;
        case 210:  //JP NC,nn
            if (!f_C) {
                jump_absolute();
            } else {
                reg_PC += 2;
            }
            break;
        case 218:  //JP C,nn
            if (f_C) {
                jump_absolute();
            } else {
                reg_PC += 2;
            }
            break;
        case 226:  //JP PO,nn
            if (!f_PV) {
                jump_absolute();
            } else {
                reg_PC += 2;
            }
            break;
        case 234:  //JP PE,nn
            if (f_PV) {
                jump_absolute();
            } else {
                reg_PC += 2;
            }
            break;
        case 242:  //JP P,nn
            if (!f_S) {
                jump_absolute();
            } else {
                reg_PC += 2;
            }
            break;
        case 250:  //JP M,nn
            if (f_S) {
            jump_absolute();
            } else {
                reg_PC += 2;
            }
            break;
        case 195:  //JP nn
            debugger._jpjr = true;
            reg_PC = peek_pc_word();
            break;
        case 203:  // Indexed CB displacement and opcode are both non-M1 reads.
            temporary = read_indexed_address();
            cb_opcode = fetch_opcode();
            execute_indexed_cb(cb_opcode, temporary);
            break;
        case 211:  //OUT (n),A
            update_states(t_states);
            t_states=4;
            timed_out_handler(make_word(reg_A, read_pc_byte()), reg_A, OutputCycle::Immediate);
            break;
        case 219:  //IN A,(n)
            update_states(t_states);
            t_states=0;
            reg_A = in_handler(make_word(reg_A, read_pc_byte()));
            break;
        case 227:  //EX (SP),IX
            temporary = index_register_value;
            index_register_value = memory.read_cpu_word(reg_SP);
            memory.write_cpu_word(reg_SP, temporary);
            irq_timing_adjustment = 1;
            break;
        case 235:  //EX DE,HL
            temporary = reg_HL;
            reg_HL = reg_DE;
            reg_DE = temporary;
            break;
        case 243:  //DI
            int_IFF1 = 0;
            int_IFF2 = 0;
            ei_counter = 0;
            break;
        case 251:  //EI
            int_IFF1 = true;
            int_IFF2 = true;
            ei_counter = 2;
            break;
        case 196:  //CALL NZ,nn
            call_absolute_if(!f_Z, opcode);
            break;
        case 204:  //CALL Z,nn
            call_absolute_if(f_Z, opcode);
            break;
        case 212:  //CALL NC,nn
            call_absolute_if(!f_C, opcode);
            break;
        case 220:  //CALL C,nn
            call_absolute_if(f_C, opcode);
            break;
        case 228:  //CALL PO,nn
            call_absolute_if(!f_PV, opcode);
            break;
        case 236:  //CALL PE,nn
            call_absolute_if(f_PV, opcode);
            break;
        case 244:  //CALL P,nn
            call_absolute_if(!f_S, opcode);
            break;
        case 252:  //CALL M,nn
            call_absolute_if(f_S, opcode);
            break;
        case 197:  //PUSH BC
            reg_SP -= 2;
            memory.write_cpu_word(reg_SP,get_BC());
            break;
        case 205:  //CALL nn
            call_absolute();
            break;
        case 213:  //PUSH DE
            reg_SP -= 2;
            memory.write_cpu_word(reg_SP, reg_DE);
            break;
        case 229:  //PUSH IX
            reg_SP -= 2;
            memory.write_cpu_word(reg_SP, index_register_value);
            break;
        case 237:  //prefix ED
            execute_ed();
            break;
        case 245:  //PUSH AF
            reg_SP -= 2;
            memory.write_cpu_word(reg_SP, (reg_A << 8) | get_F());
            break;
        case 198:  //ADD A,n
            add_a(read_pc_byte());
            break;
        case 206:  //ADC A,n
            adc_a(read_pc_byte());
            break;
        case 214:  //SUB n
            sub_a(read_pc_byte());
            break;
        case 222:  //SBC n
            sbc_a(read_pc_byte());
            break;
        case 230:  //AND n
            and_a(read_pc_byte());
            break;
        case 238:  //XOR n
            xor_a(read_pc_byte());
            break;
        case 246:  //OR n
            or_a(read_pc_byte());
            break;
        case 254:  //CP n
            cp_a(read_pc_byte());
            break;
        case 199:  // RST 0
            restart(0);
            break;
        case 207:  // RST 8
            restart(8);
            break;
        case 215:  // RST 16
            restart(16);
            break;
        case 223:  // RST 24
            restart(24);
            break;
        case 231:  // RST 32
            restart(32);
            break;
        case 239:  // RST 40
            restart(40);
            break;
        case 247:  // RST 48
            restart(48);
            break;
        case 255:  // RST 56
            restart(56);
            break;
    }

    *active_index_register = index_register_value;
}
