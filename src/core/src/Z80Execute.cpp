#include "Z80.hpp"

void Z80::execute() {
    byte displacement;
    word temporary;

    // reset debugger values
    debugger._jpjr = 0;
    debugger._ret = 0;

    // set walkpoints
    debugger.set_walkpoint(reg_PC);

    // fetch op and emulate
    refresh_counter++;
    const byte opcode = fetch_opcode();
    t_states = base_opcode_t_states.entries[opcode];

    switch (opcode) {
        case 0:  //NOP
            break;
        case 8:  //EX AF,AF'
            ex_af_af();
            break;
        case 16: //DJNZ dis
            reg_B = decrement_byte(reg_B);
            if (reg_B) {
                displacement = read_pc_byte();
                reg_PC = add_displacement(reg_PC, displacement);
                t_states += extra_opcode_t_states.entries[opcode];
            } else {
                reg_PC++;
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
        case 9:  //ADD HL,BC
            reg_HL = add_16(reg_HL, get_BC());
            break;
        case 17: //LD DE,nn
            reg_DE = read_pc_word();
            break;
        case 25: //ADD HL,DE
            reg_HL = add_16(reg_HL, reg_DE);
            break;
        case 33: //LD HL,nn
            reg_HL = read_pc_word();
            break;
        case 41: //ADD HL,HL
            reg_HL = add_16(reg_HL, reg_HL);
            break;
        case 49: //LD SP,nn
            reg_SP = read_pc_word();
            break;
        case 57: //ADD HL,SP
            reg_HL = add_16(reg_HL, reg_SP);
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
        case 34: //LD (nn),HL
            memory.write_cpu_word(read_pc_word(), reg_HL);
            break;
        case 42: //LD HL,(nn)
            reg_HL = memory.read_cpu_word(read_pc_word());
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
        case 35: //INC HL
            reg_HL++;
            irq_timing_adjustment = 1;
            break;
        case 43: //DEC HL
            reg_HL--;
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
        case 36: //INC H
            set_H(inc_8(high_byte(reg_HL)));
            break;
        case 44: //INC L
            set_L(inc_8(low_byte(reg_HL)));
            break;
        case 52: //INC (HL)
            memory.write_cpu_byte(reg_HL, inc_8(memory.read_cpu_byte(reg_HL)));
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
        case 37: //DEC H
            set_H(dec_8(high_byte(reg_HL)));
            break;
        case 45: //DEC L
            set_L(dec_8(low_byte(reg_HL)));
            break;
        case 53: //DEC (HL)
            memory.write_cpu_byte(reg_HL, dec_8(memory.read_cpu_byte(reg_HL)));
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
        case 38: //LD H,n
            set_H(read_pc_byte());
            break;
        case 46: //LD L,n
            set_L(read_pc_byte());
            break;
        case 54: //LD (HL),n
            memory.write_cpu_byte(reg_HL, read_pc_byte());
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
        case 68: //LD B,H
            reg_B = high_byte(reg_HL);
            break;
        case 69: //LD B,L
            reg_B = low_byte(reg_HL);
            break;
        case 70: //LD B,(HL)
            reg_B = memory.read_cpu_byte(reg_HL);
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
        case 76: //LD C,H
            reg_C = high_byte(reg_HL);
            break;
        case 77: //LD C,L
            reg_C = low_byte(reg_HL);
            break;
        case 78: //LD C,(HL)
            reg_C = memory.read_cpu_byte(reg_HL);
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
        case 84: //LD D,H
            set_D(high_byte(reg_HL));
            break;
        case 85: //LD D,L
            set_D(low_byte(reg_HL));
            break;
        case 86: //LD D,(HL)
            set_D(memory.read_cpu_byte(reg_HL));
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
        case 92: //LD E,H
            set_E(high_byte(reg_HL));
            break;
        case 93: //LD E,L
            set_E(low_byte(reg_HL));
            break;
        case 94: //LD E,(HL)
            set_E(memory.read_cpu_byte(reg_HL));
            break;
        case 95: //LD E,A
            set_E(reg_A);
            break;
        case 96: //LD H,B
            set_H(reg_B);
            break;
        case 97: //LD H,C
            set_H(reg_C);
            break;
        case 98: //LD H,D
            set_H(high_byte(reg_DE));
            break;
        case 99: //LD H,E
            set_H(low_byte(reg_DE));
            break;
        case 100:  //LD H,H
            break;
        case 101:  //LD H,L
            set_H(low_byte(reg_HL));
            break;
        case 102:  //LD H,(HL)
            set_H(memory.read_cpu_byte(reg_HL));
            break;
        case 103:  //LD H,A
            set_H(reg_A);
            break;
        case 104:  //LD L,B
            set_L(reg_B);
            break;
        case 105:  //LD L,C
            set_L(reg_C);
            break;
        case 106:  //LD L,D
            set_L(high_byte(reg_DE));
            break;
        case 107:  //LD L,E
            set_L(low_byte(reg_DE));
            break;
        case 108:  //LD L,H
            set_L(high_byte(reg_HL));
            break;
        case 109:  //LD L,L
            break;
        case 110:  //LD L,(HL)
            set_L(memory.read_cpu_byte(reg_HL));
            break;
        case 111:  //LD L,A
            set_L(reg_A);
            break;
        case 112:  //LD (HL),B
            memory.write_cpu_byte(reg_HL, reg_B);
            break;
        case 113:  //LD (HL),C
            memory.write_cpu_byte(reg_HL, reg_C);
            break;
        case 114:  //LD (HL),D
            memory.write_cpu_byte(reg_HL, high_byte(reg_DE));
            break;
        case 115:  //LD (HL),E
            memory.write_cpu_byte(reg_HL, low_byte(reg_DE));
            break;
        case 116:  //LD (HL),H
            memory.write_cpu_byte(reg_HL, high_byte(reg_HL));
            break;
        case 117:  //LD (HL),L
            memory.write_cpu_byte(reg_HL, low_byte(reg_HL));
            break;
        case 118:  //HALT
            halted = true;
            reg_PC--;
            break;
        case 119:  //LD (HL),A
            memory.write_cpu_byte(reg_HL, reg_A);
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
        case 124:  //LD A,H
            reg_A = high_byte(reg_HL);
            break;
        case 125:  //LD A,L
            reg_A = low_byte(reg_HL);
            break;
        case 126:  //LD A,(HL)
            reg_A = memory.read_cpu_byte(reg_HL);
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
        case 132:  //ADD A,H
            add_a(high_byte(reg_HL));
            break;
        case 133:  //ADD A,L
            add_a(low_byte(reg_HL));
            break;
        case 134:  //ADD A,(HL)
            add_a(memory.read_cpu_byte(reg_HL));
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
        case 140:  //ADC A,H
            adc_a(high_byte(reg_HL));
            break;
        case 141:  //ADC A,L
            adc_a(low_byte(reg_HL));
            break;
        case 142:  //ADC A,(HL)
            adc_a(memory.read_cpu_byte(reg_HL));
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
        case 148:  //SUB H
            sub_a(high_byte(reg_HL));
            break;
        case 149:  //SUB L
            sub_a(low_byte(reg_HL));
            break;
        case 150:  //SUB (HL)
            sub_a(memory.read_cpu_byte(reg_HL));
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
        case 156:  //SBC A,H
            sbc_a(high_byte(reg_HL));
            break;
        case 157:  //SBC A,L
            sbc_a(low_byte(reg_HL));
            break;
        case 158:  //SBC A,(HL)
            sbc_a(memory.read_cpu_byte(reg_HL));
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
        case 164:  //AND H
            and_a(high_byte(reg_HL));
            break;
        case 165:  //AND L
            and_a(low_byte(reg_HL));
            break;
        case 166:  //AND (HL)
            and_a(memory.read_cpu_byte(reg_HL));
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
        case 172:  //XOR H
            xor_a(high_byte(reg_HL));
            break;
        case 173:  //XOR L
            xor_a(low_byte(reg_HL));
            break;
        case 174:  //XOR (HL)
            xor_a(memory.read_cpu_byte(reg_HL));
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
        case 180:  //OR H
            or_a(high_byte(reg_HL));
            break;
        case 181:  //OR L
            or_a(low_byte(reg_HL));
            break;
        case 182:  //OR (HL)
            or_a(memory.read_cpu_byte(reg_HL));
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
        case 188:  //CP H
            cp_a(high_byte(reg_HL));
            break;
        case 189:  //CP L
            cp_a(low_byte(reg_HL));
            break;
        case 190:  //CP (HL)
            cp_a(memory.read_cpu_byte(reg_HL));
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
        case 225:  //POP HL
            reg_HL = memory.read_cpu_word(reg_SP);
            reg_SP += 2;
            break;
        case 233:  //JP HL
            debugger._jpjr = true;
            reg_PC = reg_HL;
            break;
        case 241:  //POP AF
            set_AF(pop_word());
            break;
        case 249:  //LD SP,HL
            reg_SP = reg_HL;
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
        case 203:  //prefix CB
            execute_cb();
            break;
        case 211:  //OUT (n),A
            update_states(t_states);
            t_states = 4;
            timed_out_handler(make_word(reg_A, read_pc_byte()), reg_A, OutputCycle::Immediate);
            break;
        case 219:  //IN A,(n)
            update_states(t_states);
            t_states = 0;
            reg_A = in_handler(make_word(reg_A, read_pc_byte()));
            break;
        case 227:  //EX (SP),HL
            temporary = reg_HL;
            reg_HL = memory.read_cpu_word(reg_SP);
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
        case 221:  // DD prefix selects IX.
            execute_indexed(reg_IX);
            break;
        case 229:  //PUSH HL
            reg_SP -= 2;
            memory.write_cpu_word(reg_SP, reg_HL);
            break;
        case 237:  //prefix ED
            execute_ed();
            break;
        case 245:  //PUSH AF
            reg_SP -= 2;
            memory.write_cpu_word(reg_SP, (reg_A << 8) | get_F());
            break;
        case 253:  // FD prefix selects IY.
            execute_indexed(reg_IY);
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

    // do wait states
    update_states(t_states);

    // interrupt?
    if (ei_counter) {
        ei_counter--;
        if (!ei_counter) {
            int_IFF1 = 1;
            int_IFF2 = 1;
            if (interrupt_pending) {
                service_maskable_interrupt();
            }
        }
    } else {
        if (interrupt_pending) {
            service_maskable_interrupt();
        }
    }
    irq_timing_adjustment = 0;
}
