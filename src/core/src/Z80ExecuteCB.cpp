#include "Z80.hpp"

void Z80::execute_cb() {
    refresh_counter++;
    const byte opcode = fetch_opcode();
    t_states += cb_opcode_t_states.entries[opcode];

    switch (opcode) {
        case 0:  //RLC B
            reg_B = rlc(reg_B);
            break;
        case 1:  //RLC C
            reg_C = rlc(reg_C);
            break;
        case 2:  //RLC D
            set_D(rlc(high_byte(reg_DE)));
            break;
        case 3:  //RLC E
            set_E(rlc(low_byte(reg_DE)));
            break;
        case 4:  //RLC H
            set_H(rlc(high_byte(reg_HL)));
            break;
        case 5:  //RLC L
            set_L(rlc(low_byte(reg_HL)));
            break;
        case 6:  //RLC (HL)
            memory.write_cpu_byte(reg_HL, rlc(memory.read_cpu_byte(reg_HL)));
            break;
        case 7:  //RLC A
            reg_A = rlc(reg_A);
            break;
        case 8:  //RRC B
            reg_B = rrc(reg_B);
            break;
        case 9:  //RRC C
            reg_C = rrc(reg_C);
            break;
        case 10: //RRC D
            set_D(rrc(high_byte(reg_DE)));
            break;
        case 11: //RRC E
            set_E(rrc(low_byte(reg_DE)));
            break;
        case 12: //RRC H
            set_H(rrc(high_byte(reg_HL)));
            break;
        case 13: //RRC L
            set_L(rrc(low_byte(reg_HL)));
            break;
        case 14: //RRC (HL)
            memory.write_cpu_byte(reg_HL, rrc(memory.read_cpu_byte(reg_HL)));
            break;
        case 15: //RRC A
            reg_A = rrc(reg_A);
            break;
        case 16: //RL B
            reg_B = rl(reg_B);
            break;
        case 17: //RL C
            reg_C = rl(reg_C);
            break;
        case 18: //RL D
            set_D(rl(high_byte(reg_DE)));
            break;
        case 19: //RL E
            set_E(rl(low_byte(reg_DE)));
            break;
        case 20: //RL H
            set_H(rl(high_byte(reg_HL)));
            break;
        case 21: //RL L
            set_L(rl(low_byte(reg_HL)));
            break;
        case 22: //RL (HL)
            memory.write_cpu_byte(reg_HL, rl(memory.read_cpu_byte(reg_HL)));
            break;
        case 23: //RL A
            reg_A = rl(reg_A);
            break;
        case 24: //RR B
            reg_B = rr(reg_B);
            break;
        case 25: //RR C
            reg_C = rr(reg_C);
            break;
        case 26: //RR D
            set_D(rr(high_byte(reg_DE)));
            break;
        case 27: //RR E
            set_E(rr(low_byte(reg_DE)));
            break;
        case 28: //RR H
            set_H(rr(high_byte(reg_HL)));
            break;
        case 29: //RR L
            set_L(rr(low_byte(reg_HL)));
            break;
        case 30: //RR (HL)
            memory.write_cpu_byte(reg_HL, rr(memory.read_cpu_byte(reg_HL)));
            break;
        case 31: //RR A
            reg_A = rr(reg_A);
            break;
        case 32: //SLA B
            reg_B = sla(reg_B);
            break;
        case 33: //SLA C
            reg_C = sla(reg_C);
            break;
        case 34: //SLA D
            set_D(sla(high_byte(reg_DE)));
            break;
        case 35: //SLA E
            set_E(sla(low_byte(reg_DE)));
            break;
        case 36: //SLA H
            set_H(sla(high_byte(reg_HL)));
            break;
        case 37: //SLA L
            set_L(sla(low_byte(reg_HL)));
            break;
        case 38: //SLA (HL)
            memory.write_cpu_byte(reg_HL, sla(memory.read_cpu_byte(reg_HL)));
            break;
        case 39: //SLA A
            reg_A = sla(reg_A);
            break;
        case 40: //SRA B
            reg_B = sra(reg_B);
            break;
        case 41: //SRA C
            reg_C = sra(reg_C);
            break;
        case 42: //SRA D
            set_D(sra(high_byte(reg_DE)));
            break;
        case 43: //SRA E
            set_E(sra(low_byte(reg_DE)));
            break;
        case 44: //SRA H
            set_H(sra(high_byte(reg_HL)));
            break;
        case 45: //SRA L
            set_L(sra(low_byte(reg_HL)));
            break;
        case 46: //SRA (HL)
            memory.write_cpu_byte(reg_HL, sra(memory.read_cpu_byte(reg_HL)));
            break;
        case 47: //SRA A
            reg_A = sra(reg_A);
            break;
        case 48: //SLL B
            reg_B = sll(reg_B);
            break;
        case 49: //SLL C
            reg_C = sll(reg_C);
            break;
        case 50: //SLL D
            set_D(sll(high_byte(reg_DE)));
            break;
        case 51: //SLL E
            set_E(sll(low_byte(reg_DE)));
            break;
        case 52: //SLL H
            set_H(sll(high_byte(reg_HL)));
            break;
        case 53: //SLL L
            set_L(sll(low_byte(reg_HL)));
            break;
        case 54: //SLL (HL)
            memory.write_cpu_byte(reg_HL, sll(memory.read_cpu_byte(reg_HL)));
            break;
        case 55: //SLL A
            reg_A = sll(reg_A);
            break;
        case 56: //SRL B
            reg_B = srl(reg_B);
            break;
        case 57: //SRL C
            reg_C = srl(reg_C);
            break;
        case 58: //SRL D
            set_D(srl(high_byte(reg_DE)));
            break;
        case 59: //SRL E
            set_E(srl(low_byte(reg_DE)));
            break;
        case 60: //SRL H
            set_H(srl(high_byte(reg_HL)));
            break;
        case 61: //SRL L
            set_L(srl(low_byte(reg_HL)));
            break;
        case 62: //SRL (HL)
            memory.write_cpu_byte(reg_HL, srl(memory.read_cpu_byte(reg_HL)));
            break;
        case 63: //SRL A
            reg_A = srl(reg_A);
            break;
        case 64: //BIT 0,B
            bit(0x1, reg_B);
            break;
        case 65: //BIT 0,C
            bit(1, reg_C);
            break;
        case 66: //BIT 0,D
            bit(1, high_byte(reg_DE));
            break;
        case 67: //BIT 0,E
            bit(1, low_byte(reg_DE));
            break;
        case 68: //BIT 0,H
            bit(1, high_byte(reg_HL));
            break;
        case 69: //BIT 0,L
            bit(1, low_byte(reg_HL));
            break;
        case 70: //BIT 0,(HL)
            bit(1, memory.read_cpu_byte(reg_HL));
            break;
        case 71: //BIT 0,A
            bit(1, reg_A);
            break;
        case 72: //BIT 1,B
            bit(2, reg_B);
            break;
        case 73: //BIT 1,C
            bit(2, reg_C);
            break;
        case 74: //BIT 1,D
            bit(2, high_byte(reg_DE));
            break;
        case 75: //BIT 1,E
            bit(2, low_byte(reg_DE));
            break;
        case 76: //BIT 1,H
            bit(2, high_byte(reg_HL));
            break;
        case 77: //BIT 1,L
            bit(2, low_byte(reg_HL));
            break;
        case 78: //BIT 1,(HL)
            bit(2, memory.read_cpu_byte(reg_HL));
            break;
        case 79: //BIT 1,A
            bit(2, reg_A);
            break;
        case 80: //BIT 2,B
            bit(4, reg_B);
            break;
        case 81: //BIT 2,C
            bit(4, reg_C);
            break;
        case 82: //BIT 2,D
            bit(4, high_byte(reg_DE));
            break;
        case 83: //BIT 2,E
            bit(4, low_byte(reg_DE));
            break;
        case 84: //BIT 2,H
            bit(4, high_byte(reg_HL));
            break;
        case 85: //BIT 2,L
            bit(4, low_byte(reg_HL));
            break;
        case 86: //BIT 2,(HL)
            bit(4, memory.read_cpu_byte(reg_HL));
            break;
        case 87: //BIT 2,A
            bit(4, reg_A);
            break;
        case 88: //BIT 3,B
            bit(8, reg_B);
            break;
        case 89: //BIT 3,C
            bit(8, reg_C);
            break;
        case 90: //BIT 3,D
            bit(8, high_byte(reg_DE));
            break;
        case 91: //BIT 3,E
            bit(8, low_byte(reg_DE));
            break;
        case 92: //BIT 3,H
            bit(8, high_byte(reg_HL));
            break;
        case 93: //BIT 3,L
            bit(8, low_byte(reg_HL));
            break;
        case 94: //BIT 3,(HL)
            bit(8, memory.read_cpu_byte(reg_HL));
            break;
        case 95: //BIT 3,A
            bit(8, reg_A);
            break;
        case 96: //BIT 4,B
            bit(0x10, reg_B);
            break;
        case 97: //BIT 4,C
            bit(0x10, reg_C);
            break;
        case 98: //BIT 4,D
            bit(0x10, high_byte(reg_DE));
            break;
        case 99: //BIT 4,E
            bit(0x10, low_byte(reg_DE));
            break;
        case 100:  //BIT 4,H
            bit(0x10, high_byte(reg_HL));
            break;
        case 101:  //BIT 4,L
            bit(0x10, low_byte(reg_HL));
            break;
        case 102:  //BIT 4,(HL)
            bit(0x10, memory.read_cpu_byte(reg_HL));
            break;
        case 103:  //BIT 4,A
            bit(0x10, reg_A);
            break;
        case 104:  //BIT 5,B
            bit(0x20, reg_B);
            break;
        case 105:  //BIT 5,C
            bit(0x20, reg_C);
            break;
        case 106:  //BIT 5,D
            bit(0x20, high_byte(reg_DE));
            break;
        case 107:  //BIT 5,E
            bit(0x20, low_byte(reg_DE));
            break;
        case 108:  //BIT 5,H
            bit(0x20, high_byte(reg_HL));
            break;
        case 109:  //BIT 5,L
            bit(0x20, low_byte(reg_HL));
            break;
        case 110:  //BIT 5,(HL)
            bit(0x20, memory.read_cpu_byte(reg_HL));
            break;
        case 111:  //BIT 5,A
            bit(0x20, reg_A);
            break;
        case 112:  //BIT 6,B
            bit(0x40, reg_B);
            break;
        case 113:  //BIT 6,C
            bit(0x40, reg_C);
            break;
        case 114:  //BIT 6,D
            bit(0x40, high_byte(reg_DE));
            break;
        case 115:  //BIT 6,E
            bit(0x40, low_byte(reg_DE));
            break;
        case 116:  //BIT 6,H
            bit(0x40, high_byte(reg_HL));
            break;
        case 117:  //BIT 6,L
            bit(0x40, low_byte(reg_HL));
            break;
        case 118:  //BIT 6,(HL)
            bit(0x40, memory.read_cpu_byte(reg_HL));
            break;
        case 119:  //BIT 6,A
            bit(0x40, reg_A);
            break;
        case 120:  //BIT 7,B
            bit(0x80, reg_B);
            break;
        case 121:  //BIT 7,C
            bit(0x80, reg_C);
            break;
        case 122:  //BIT 7,D
            bit(0x80, high_byte(reg_DE));
            break;
        case 123:  //BIT 7,E
            bit(0x80, low_byte(reg_DE));
            break;
        case 124:  //BIT 7,H
            bit(0x80, high_byte(reg_HL));
            break;
        case 125:  //BIT 7,L
            bit(0x80, low_byte(reg_HL));
            break;
        case 126:  //BIT 7,(HL)
            bit(0x80, memory.read_cpu_byte(reg_HL));
            break;
        case 127:  //BIT 7,A
            bit(0x80, reg_A);
            break;
        case 128:  //RES 0,B
            reg_B = bit_res(1, reg_B);
            break;
        case 129:  //RES 0,C
            reg_C = bit_res(1, reg_C);
            break;
        case 130:  //RES 0,D
            set_D(bit_res(1, high_byte(reg_DE)));
            break;
        case 131:  //RES 0,E
            set_E(bit_res(1, low_byte(reg_DE)));
            break;
        case 132:  //RES 0,H
            set_H(bit_res(1, high_byte(reg_HL)));
            break;
        case 133:  //RES 0,L
            set_L(bit_res(1, low_byte(reg_HL)));
            break;
        case 134:  //RES 0,(HL)
            memory.write_cpu_byte(reg_HL, bit_res(0x1, memory.read_cpu_byte(reg_HL)));
            break;
        case 135:  //RES 0,A
            reg_A = bit_res(1, reg_A);
            break;
        case 136:  //RES 1,B
            reg_B = bit_res(2, reg_B);
            break;
        case 137:  //RES 1,C
            reg_C = bit_res(2, reg_C);
            break;
        case 138:  //RES 1,D
            set_D(bit_res(2, high_byte(reg_DE)));
            break;
        case 139:  //RES 1,E
            set_E(bit_res(2, low_byte(reg_DE)));
            break;
        case 140:  //RES 1,H
            set_H(bit_res(2, high_byte(reg_HL)));
            break;
        case 141:  //RES 1,L
            set_L(bit_res(2, low_byte(reg_HL)));
            break;
        case 142:  //RES 1,(HL)
            memory.write_cpu_byte(reg_HL, bit_res(2, memory.read_cpu_byte(reg_HL)));
            break;
        case 143:  //RES 1,A
            reg_A = bit_res(2, reg_A);
            break;
        case 144:  //RES 2,B
            reg_B = bit_res(4, reg_B);
            break;
        case 145:  //RES 2,C
            reg_C = bit_res(4, reg_C);
            break;
        case 146:  //RES 2,D
            set_D(bit_res(4, high_byte(reg_DE)));
            break;
        case 147:  //RES 2,E
            set_E(bit_res(4, low_byte(reg_DE)));
            break;
        case 148:  //RES 2,H
            set_H(bit_res(4, high_byte(reg_HL)));
            break;
        case 149:  //RES 2,L
            set_L(bit_res(4, low_byte(reg_HL)));
            break;
        case 150:  //RES 2,(HL)
            memory.write_cpu_byte(reg_HL, bit_res(4, memory.read_cpu_byte(reg_HL)));
            break;
        case 151:  //RES 2,A
            reg_A = bit_res(4, reg_A);
            break;
        case 152:  //RES 3,B
            reg_B = bit_res(8, reg_B);
            break;
        case 153:  //RES 3,C
            reg_C = bit_res(8, reg_C);
            break;
        case 154:  //RES 3,D
            set_D(bit_res(8, high_byte(reg_DE)));
            break;
        case 155:  //RES 3,E
            set_E(bit_res(8, low_byte(reg_DE)));
            break;
        case 156:  //RES 3,H
            set_H(bit_res(8, high_byte(reg_HL)));
            break;
        case 157:  //RES 3,L
            set_L(bit_res(8, low_byte(reg_HL)));
            break;
        case 158:  //RES 3,(HL)
            memory.write_cpu_byte(reg_HL, bit_res(8, memory.read_cpu_byte(reg_HL)));
            break;
        case 159:  //RES 3,A
            reg_A = bit_res(8, reg_A);
            break;
        case 160:  //RES 4,B
            reg_B = bit_res(0x10, reg_B);
            break;
        case 161:  //RES 4,C
            reg_C = bit_res(0x10, reg_C);
            break;
        case 162:  //RES 4,D
            set_D(bit_res(0x10, high_byte(reg_DE)));
            break;
        case 163:  //RES 4,E
            set_E(bit_res(0x10, low_byte(reg_DE)));
            break;
        case 164:  //RES 4,H
            set_H(bit_res(0x10, high_byte(reg_HL)));
            break;
        case 165:  //RES 4,L
            set_L(bit_res(0x10, low_byte(reg_HL)));
            break;
        case 166:  //RES 4,(HL)
            memory.write_cpu_byte(reg_HL, bit_res(0x10, memory.read_cpu_byte(reg_HL)));
            break;
        case 167:  //RES 4,A
            reg_A = bit_res(0x10, reg_A);
            break;
        case 168:  //RES 5,B
            reg_B = bit_res(0x20, reg_B);
            break;
        case 169:  //RES 5,C
            reg_C = bit_res(0x20, reg_C);
            break;
        case 170:  //RES 5,D
            set_D(bit_res(0x20, high_byte(reg_DE)));
            break;
        case 171:  //RES 5,E
            set_E(bit_res(0x20, low_byte(reg_DE)));
            break;
        case 172:  //RES 5,H
            set_H( bit_res(0x20, high_byte(reg_HL)));
            break;
        case 173:  //RES 5,L
            set_L(bit_res(0x20, low_byte(reg_HL)));
            break;
        case 174:  //RES 5,(HL)
            memory.write_cpu_byte(reg_HL, bit_res(0x20, memory.read_cpu_byte(reg_HL)));
            break;
        case 175:  //RES 5,A
            reg_A = bit_res(0x20, reg_A);
            break;
        case 176:  //RES 6,B
            reg_B = bit_res(0x40, reg_B);
            break;
        case 177:  //RES 6,C
            reg_C = bit_res(0x40, reg_C);
            break;
        case 178:  //RES 6,D
            set_D(bit_res(0x40, high_byte(reg_DE)));
            break;
        case 179:  //RES 6,E
            set_E(bit_res(0x40, low_byte(reg_DE)));
            break;
        case 180:  //RES 6,H
            set_H(bit_res(0x40, high_byte(reg_HL)));
            break;
        case 181:  //RES 6,L
            set_L(bit_res(0x40, low_byte(reg_HL)));
            break;
        case 182:  //RES 6,(HL)
            memory.write_cpu_byte(reg_HL, bit_res(0x40, memory.read_cpu_byte(reg_HL)));
            break;
        case 183:  //RES 6,A
            reg_A = bit_res(0x40, reg_A);
            break;
        case 184:  //RES 7,B
            reg_B = bit_res(0x80, reg_B);
            break;
        case 185:  //RES 7,C
            reg_C = bit_res(0x80, reg_C);
            break;
        case 186:  //RES 7,D
            set_D(bit_res(0x80, high_byte(reg_DE)));
            break;
        case 187:  //RES 7,E
            set_E(bit_res(0x80, low_byte(reg_DE)));
            break;
        case 188:  //RES 7,H
            set_H(bit_res(0x80, high_byte(reg_HL)));
            break;
        case 189:  //RES 7,L
            set_L(bit_res(0x80, low_byte(reg_HL)));
            break;
        case 190:  //RES 7,(HL)
            memory.write_cpu_byte(reg_HL, bit_res(0x80, memory.read_cpu_byte(reg_HL)));
            break;
        case 191:  //RES 7,A
            reg_A = bit_res(0x80, reg_A);
            break;
        case 192:  //SET 0,B
            reg_B = bit_set(1, reg_B);
            break;
        case 193:  //SET 0,C
            reg_C = bit_set(1, reg_C);
            break;
        case 194:  //SET 0,D
            set_D(bit_set(1, high_byte(reg_DE)));
            break;
        case 195:  //SET 0,E
            set_E(bit_set(1, low_byte(reg_DE)));
            break;
        case 196:  //SET 0,H
            set_H(bit_set(1, high_byte(reg_HL)));
            break;
        case 197:  //SET 0,L
            set_L(bit_set(1, low_byte(reg_HL)));
            break;
        case 198:  //SET 0,(HL)
            memory.write_cpu_byte(reg_HL, bit_set(1, memory.read_cpu_byte(reg_HL)));
            break;
        case 199:  //SET 0,A
            reg_A = bit_set(1, reg_A);
            break;
        case 200:  //SET 1,B
            reg_B = bit_set(2, reg_B);
            break;
        case 201:  //SET 1,C
            reg_C = bit_set(2, reg_C);
            break;
        case 202:  //SET 1,D
            set_D(bit_set(2, high_byte(reg_DE)));
            break;
        case 203:  //SET 1,E
            set_E(bit_set(2, low_byte(reg_DE)));
            break;
        case 204:  //SET 1,H
            set_H(bit_set(2, high_byte(reg_HL)));
            break;
        case 205:  //SET 1,L
            set_L(bit_set(2, low_byte(reg_HL)));
            break;
        case 206:  //SET 1,(HL)
            memory.write_cpu_byte(reg_HL, bit_set(2, memory.read_cpu_byte(reg_HL)));
            break;
        case 207:  //SET 1,A
            reg_A = bit_set(2, reg_A);
            break;
        case 208:  //SET 2,B
            reg_B = bit_set(4, reg_B);
            break;
        case 209:  //SET 2,C
            reg_C = bit_set(4, reg_C);
            break;
        case 210:  //SET 2,D
            set_D(bit_set(4, high_byte(reg_DE)));
            break;
        case 211:  //SET 2,E
            set_E(bit_set(4, low_byte(reg_DE)));
            break;
        case 212:  //SET 2,H
            set_H(bit_set(4, high_byte(reg_HL)));
            break;
        case 213:  //SET 2,L
            set_L(bit_set(4, low_byte(reg_HL)));
            break;
        case 214:  //SET 2,(HL)
            memory.write_cpu_byte(reg_HL, bit_set(0x4, memory.read_cpu_byte(reg_HL)));
            break;
        case 215:  //SET 2,A
            reg_A = bit_set(4, reg_A);
            break;
        case 216:  //SET 3,B
            reg_B = bit_set(8, reg_B);
            break;
        case 217:  //SET 3,C
            reg_C = bit_set(8, reg_C);
            break;
        case 218:  //SET 3,D
            set_D(bit_set(8, high_byte(reg_DE)));
            break;
        case 219:  //SET 3,E
            set_E(bit_set(8, low_byte(reg_DE)));
            break;
        case 220:  //SET 3,H
            set_H(bit_set(8, high_byte(reg_HL)));
            break;
        case 221:  //SET 3,L
            set_L(bit_set(8, low_byte(reg_HL)));
            break;
        case 222:  //SET 3,(HL)
            memory.write_cpu_byte(reg_HL, bit_set(0x8, memory.read_cpu_byte(reg_HL)));
            break;
        case 223:  //SET 3,A
            reg_A = bit_set(8, reg_A);
            break;
        case 224:  //SET 4,B
            reg_B = bit_set(0x10, reg_B);
            break;
        case 225:  //SET 4,C
            reg_C = bit_set(0x10, reg_C);
            break;
        case 226:  //SET 4,D
            set_D(bit_set(0x10, high_byte(reg_DE)));
            break;
        case 227:  //SET 4,E
            set_E(bit_set(0x10, low_byte(reg_DE)));
            break;
        case 228:  //SET 4,H
            set_H(bit_set(0x10, high_byte(reg_HL)));
            break;
        case 229:  //SET 4,L
            set_L(bit_set(0x10, low_byte(reg_HL)));
            break;
        case 230:  //SET 4,(HL)
            memory.write_cpu_byte(reg_HL, bit_set(0x10, memory.read_cpu_byte(reg_HL)));
            break;
        case 231:  //SET 4,A
            reg_A = bit_set(0x10, reg_A);
            break;
        case 232:  //SET 5,B
            reg_B = bit_set(0x20, reg_B);
            break;
        case 233:  //SET 5,C
            reg_C = bit_set(0x20, reg_C);
            break;
        case 234:  //SET 5,D
            set_D(bit_set(0x20, high_byte(reg_DE)));
            break;
        case 235:  //SET 5,E
            set_E(bit_set(0x20, low_byte(reg_DE)));
            break;
        case 236:  //SET 5,H
            set_H(bit_set(0x20, high_byte(reg_HL)));
            break;
        case 237:  //SET 5,L
            set_L(bit_set(0x20, low_byte(reg_HL)));
            break;
        case 238:  //SET 5,(HL)
            memory.write_cpu_byte(reg_HL, bit_set(0x20, memory.read_cpu_byte(reg_HL)));
            break;
        case 239:  //SET 5,A
            reg_A = bit_set(0x20, reg_A);
            break;
        case 240:  //SET 6,B
            reg_B = bit_set(0x40, reg_B);
            break;
        case 241:  //SET 6,C
            reg_C = bit_set(0x40, reg_C);
            break;
        case 242:  //SET 6,D
            set_D(bit_set(0x40, high_byte(reg_DE)));
            break;
        case 243:  //SET 6,E
            set_E(bit_set(0x40, low_byte(reg_DE)));
            break;
        case 244:  //SET 6,H
            set_H(bit_set(0x40, high_byte(reg_HL)));
            break;
        case 245:  //SET 6,L
            set_L(bit_set(0x40, low_byte(reg_HL)));
            break;
        case 246:  //SET 6,(HL)
            memory.write_cpu_byte(reg_HL, bit_set(0x40, memory.read_cpu_byte(reg_HL)));
            break;
        case 247:  //SET 6,A
            reg_A = bit_set(0x40, reg_A);
            break;
        case 248:  //SET 7,B
            reg_B = bit_set(0x80, reg_B);
            break;
        case 249:  //SET 7,C
            reg_C = bit_set(0x80, reg_C);
            break;
        case 250:  //SET 7,D
            set_D(bit_set(0x80, high_byte(reg_DE)));
            break;
        case 251:  //SET 7,E
            set_E(bit_set(0x80, low_byte(reg_DE)));
            break;
        case 252:  //SET 7,H
            set_H(bit_set(0x80, high_byte(reg_HL)));
            break;
        case 253:  //SET 7,L
            set_L(bit_set(0x80, low_byte(reg_HL)));
            break;
        case 254:  //SET 7,(HL)
            memory.write_cpu_byte(reg_HL, bit_set(0x80, memory.read_cpu_byte(reg_HL)));
            break;
        case 255:  //SET 7,A
            reg_A = bit_set(0x80, reg_A);
            break;
    }
}
