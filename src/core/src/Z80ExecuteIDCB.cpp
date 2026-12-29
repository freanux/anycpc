#include "Z80.hpp"

template<Z80::IndexedCbTarget Target>
void Z80::write_indexed_cb_result(word address, byte value) {
    // The register copy precedes the write to the indexed memory operand.
    if constexpr (Target == IndexedCbTarget::B) {
        reg_B = value;
    } else if constexpr (Target == IndexedCbTarget::C) {
        reg_C = value;
    } else if constexpr (Target == IndexedCbTarget::D) {
        set_D(value);
    } else if constexpr (Target == IndexedCbTarget::E) {
        set_E(value);
    } else if constexpr (Target == IndexedCbTarget::H) {
        set_H(value);
    } else if constexpr (Target == IndexedCbTarget::L) {
        set_L(value);
    } else if constexpr (Target == IndexedCbTarget::A) {
        reg_A = value;
    }
    memory.write_cpu_byte(address, value);
}

// The caller reads the displacement and opcode. IX in the comments also denotes IY for FD.
void Z80::execute_indexed_cb(byte opcode, word address) {
    t_states += indexed_cb_opcode_t_states.entries[opcode];

    switch (opcode) {
        case 0: // RLC (IX+d)->B
            write_indexed_cb_result<IndexedCbTarget::B>(address, rlc(memory.read_cpu_byte(address)));
            break;
        case 1: // RLC (IX+d)->C
            write_indexed_cb_result<IndexedCbTarget::C>(address, rlc(memory.read_cpu_byte(address)));
            break;
        case 2: // RLC (IX+d)->D
            write_indexed_cb_result<IndexedCbTarget::D>(address, rlc(memory.read_cpu_byte(address)));
            break;
        case 3: // RLC (IX+d)->E
            write_indexed_cb_result<IndexedCbTarget::E>(address, rlc(memory.read_cpu_byte(address)));
            break;
        case 4: // RLC (IX+d)->H
            write_indexed_cb_result<IndexedCbTarget::H>(address, rlc(memory.read_cpu_byte(address)));
            break;
        case 5: // RLC (IX+d)->L
            write_indexed_cb_result<IndexedCbTarget::L>(address, rlc(memory.read_cpu_byte(address)));
            break;
        case 6: // RLC (IX+d)
            write_indexed_cb_result<IndexedCbTarget::Memory>(address, rlc(memory.read_cpu_byte(address)));
            break;
        case 7: // RLC (IX+d)->A
            write_indexed_cb_result<IndexedCbTarget::A>(address, rlc(memory.read_cpu_byte(address)));
            break;
        case 8: // RRC (IX+d)->B
            write_indexed_cb_result<IndexedCbTarget::B>(address, rrc(memory.read_cpu_byte(address)));
            break;
        case 9: // RRC (IX+d)->C
            write_indexed_cb_result<IndexedCbTarget::C>(address, rrc(memory.read_cpu_byte(address)));
            break;
        case 10: // RRC (IX+d)->D
            write_indexed_cb_result<IndexedCbTarget::D>(address, rrc(memory.read_cpu_byte(address)));
            break;
        case 11: // RRC (IX+d)->E
            write_indexed_cb_result<IndexedCbTarget::E>(address, rrc(memory.read_cpu_byte(address)));
            break;
        case 12: // RRC (IX+d)->H
            write_indexed_cb_result<IndexedCbTarget::H>(address, rrc(memory.read_cpu_byte(address)));
            break;
        case 13: // RRC (IX+d)->L
            write_indexed_cb_result<IndexedCbTarget::L>(address, rrc(memory.read_cpu_byte(address)));
            break;
        case 14: // RRC (IX+d)
            write_indexed_cb_result<IndexedCbTarget::Memory>(address, rrc(memory.read_cpu_byte(address)));
            break;
        case 15: // RRC (IX+d)->A
            write_indexed_cb_result<IndexedCbTarget::A>(address, rrc(memory.read_cpu_byte(address)));
            break;
        case 16: // RL (IX+d)->B
            write_indexed_cb_result<IndexedCbTarget::B>(address, rl(memory.read_cpu_byte(address)));
            break;
        case 17: // RL (IX+d)->C
            write_indexed_cb_result<IndexedCbTarget::C>(address, rl(memory.read_cpu_byte(address)));
            break;
        case 18: // RL (IX+d)->D
            write_indexed_cb_result<IndexedCbTarget::D>(address, rl(memory.read_cpu_byte(address)));
            break;
        case 19: // RL (IX+d)->E
            write_indexed_cb_result<IndexedCbTarget::E>(address, rl(memory.read_cpu_byte(address)));
            break;
        case 20: // RL (IX+d)->H
            write_indexed_cb_result<IndexedCbTarget::H>(address, rl(memory.read_cpu_byte(address)));
            break;
        case 21: // RL (IX+d)->L
            write_indexed_cb_result<IndexedCbTarget::L>(address, rl(memory.read_cpu_byte(address)));
            break;
        case 22: // RL (IX+d)
            write_indexed_cb_result<IndexedCbTarget::Memory>(address, rl(memory.read_cpu_byte(address)));
            break;
        case 23: // RL (IX+d)->A
            write_indexed_cb_result<IndexedCbTarget::A>(address, rl(memory.read_cpu_byte(address)));
            break;
        case 24: // RR (IX+d)->B
            write_indexed_cb_result<IndexedCbTarget::B>(address, rr(memory.read_cpu_byte(address)));
            break;
        case 25: // RR (IX+d)->C
            write_indexed_cb_result<IndexedCbTarget::C>(address, rr(memory.read_cpu_byte(address)));
            break;
        case 26: // RR (IX+d)->D
            write_indexed_cb_result<IndexedCbTarget::D>(address, rr(memory.read_cpu_byte(address)));
            break;
        case 27: // RR (IX+d)->E
            write_indexed_cb_result<IndexedCbTarget::E>(address, rr(memory.read_cpu_byte(address)));
            break;
        case 28: // RR (IX+d)->H
            write_indexed_cb_result<IndexedCbTarget::H>(address, rr(memory.read_cpu_byte(address)));
            break;
        case 29: // RR (IX+d)->L
            write_indexed_cb_result<IndexedCbTarget::L>(address, rr(memory.read_cpu_byte(address)));
            break;
        case 30: // RR (IX+d)
            write_indexed_cb_result<IndexedCbTarget::Memory>(address, rr(memory.read_cpu_byte(address)));
            break;
        case 31: // RR (IX+d)->A
            write_indexed_cb_result<IndexedCbTarget::A>(address, rr(memory.read_cpu_byte(address)));
            break;
        case 32: // SLA (IX+d)->B
            write_indexed_cb_result<IndexedCbTarget::B>(address, sla(memory.read_cpu_byte(address)));
            break;
        case 33: // SLA (IX+d)->C
            write_indexed_cb_result<IndexedCbTarget::C>(address, sla(memory.read_cpu_byte(address)));
            break;
        case 34: // SLA (IX+d)->D
            write_indexed_cb_result<IndexedCbTarget::D>(address, sla(memory.read_cpu_byte(address)));
            break;
        case 35: // SLA (IX+d)->E
            write_indexed_cb_result<IndexedCbTarget::E>(address, sla(memory.read_cpu_byte(address)));
            break;
        case 36: // SLA (IX+d)->H
            write_indexed_cb_result<IndexedCbTarget::H>(address, sla(memory.read_cpu_byte(address)));
            break;
        case 37: // SLA (IX+d)->L
            write_indexed_cb_result<IndexedCbTarget::L>(address, sla(memory.read_cpu_byte(address)));
            break;
        case 38: // SLA (IX+d)
            write_indexed_cb_result<IndexedCbTarget::Memory>(address, sla(memory.read_cpu_byte(address)));
            break;
        case 39: // SLA (IX+d)->A
            write_indexed_cb_result<IndexedCbTarget::A>(address, sla(memory.read_cpu_byte(address)));
            break;
        case 40: // SRA (IX+d)->B
            write_indexed_cb_result<IndexedCbTarget::B>(address, sra(memory.read_cpu_byte(address)));
            break;
        case 41: // SRA (IX+d)->C
            write_indexed_cb_result<IndexedCbTarget::C>(address, sra(memory.read_cpu_byte(address)));
            break;
        case 42: // SRA (IX+d)->D
            write_indexed_cb_result<IndexedCbTarget::D>(address, sra(memory.read_cpu_byte(address)));
            break;
        case 43: // SRA (IX+d)->E
            write_indexed_cb_result<IndexedCbTarget::E>(address, sra(memory.read_cpu_byte(address)));
            break;
        case 44: // SRA (IX+d)->H
            write_indexed_cb_result<IndexedCbTarget::H>(address, sra(memory.read_cpu_byte(address)));
            break;
        case 45: // SRA (IX+d)->L
            write_indexed_cb_result<IndexedCbTarget::L>(address, sra(memory.read_cpu_byte(address)));
            break;
        case 46: // SRA (IX+d)
            write_indexed_cb_result<IndexedCbTarget::Memory>(address, sra(memory.read_cpu_byte(address)));
            break;
        case 47: // SRA (IX+d)->A
            write_indexed_cb_result<IndexedCbTarget::A>(address, sra(memory.read_cpu_byte(address)));
            break;
        case 48: // SLL (IX+d)->B
            write_indexed_cb_result<IndexedCbTarget::B>(address, sll(memory.read_cpu_byte(address)));
            break;
        case 49: // SLL (IX+d)->C
            write_indexed_cb_result<IndexedCbTarget::C>(address, sll(memory.read_cpu_byte(address)));
            break;
        case 50: // SLL (IX+d)->D
            write_indexed_cb_result<IndexedCbTarget::D>(address, sll(memory.read_cpu_byte(address)));
            break;
        case 51: // SLL (IX+d)->E
            write_indexed_cb_result<IndexedCbTarget::E>(address, sll(memory.read_cpu_byte(address)));
            break;
        case 52: // SLL (IX+d)->H
            write_indexed_cb_result<IndexedCbTarget::H>(address, sll(memory.read_cpu_byte(address)));
            break;
        case 53: // SLL (IX+d)->L
            write_indexed_cb_result<IndexedCbTarget::L>(address, sll(memory.read_cpu_byte(address)));
            break;
        case 54: // SLL (IX+d)
            write_indexed_cb_result<IndexedCbTarget::Memory>(address, sll(memory.read_cpu_byte(address)));
            break;
        case 55: // SLL (IX+d)->A
            write_indexed_cb_result<IndexedCbTarget::A>(address, sll(memory.read_cpu_byte(address)));
            break;
        case 56: // SRL (IX+d)->B
            write_indexed_cb_result<IndexedCbTarget::B>(address, srl(memory.read_cpu_byte(address)));
            break;
        case 57: // SRL (IX+d)->C
            write_indexed_cb_result<IndexedCbTarget::C>(address, srl(memory.read_cpu_byte(address)));
            break;
        case 58: // SRL (IX+d)->D
            write_indexed_cb_result<IndexedCbTarget::D>(address, srl(memory.read_cpu_byte(address)));
            break;
        case 59: // SRL (IX+d)->E
            write_indexed_cb_result<IndexedCbTarget::E>(address, srl(memory.read_cpu_byte(address)));
            break;
        case 60: // SRL (IX+d)->H
            write_indexed_cb_result<IndexedCbTarget::H>(address, srl(memory.read_cpu_byte(address)));
            break;
        case 61: // SRL (IX+d)->L
            write_indexed_cb_result<IndexedCbTarget::L>(address, srl(memory.read_cpu_byte(address)));
            break;
        case 62: // SRL (IX+d)
            write_indexed_cb_result<IndexedCbTarget::Memory>(address, srl(memory.read_cpu_byte(address)));
            break;
        case 63: // SRL (IX+d)->A
            write_indexed_cb_result<IndexedCbTarget::A>(address, srl(memory.read_cpu_byte(address)));
            break;
        case 64:
        case 65:
        case 66:
        case 67:
        case 68:
        case 69:
        case 70:
        case 71: // BIT 0,(IX+d)
            bit(0x01, memory.read_cpu_byte(address));
            break;
        case 72:
        case 73:
        case 74:
        case 75:
        case 76:
        case 77:
        case 78:
        case 79: // BIT 1,(IX+d)
            bit(0x02, memory.read_cpu_byte(address));
            break;
        case 80:
        case 81:
        case 82:
        case 83:
        case 84:
        case 85:
        case 86:
        case 87: // BIT 2,(IX+d)
            bit(0x04, memory.read_cpu_byte(address));
            break;
        case 88:
        case 89:
        case 90:
        case 91:
        case 92:
        case 93:
        case 94:
        case 95: // BIT 3,(IX+d)
            bit(0x08, memory.read_cpu_byte(address));
            break;
        case 96:
        case 97:
        case 98:
        case 99:
        case 100:
        case 101:
        case 102:
        case 103: // BIT 4,(IX+d)
            bit(0x10, memory.read_cpu_byte(address));
            break;
        case 104:
        case 105:
        case 106:
        case 107:
        case 108:
        case 109:
        case 110:
        case 111: // BIT 5,(IX+d)
            bit(0x20, memory.read_cpu_byte(address));
            break;
        case 112:
        case 113:
        case 114:
        case 115:
        case 116:
        case 117:
        case 118:
        case 119: // BIT 6,(IX+d)
            bit(0x40, memory.read_cpu_byte(address));
            break;
        case 120:
        case 121:
        case 122:
        case 123:
        case 124:
        case 125:
        case 126:
        case 127: // BIT 7,(IX+d)
            bit(0x80, memory.read_cpu_byte(address));
            break;
        case 128: // RES 0,(IX+d)->B
            write_indexed_cb_result<IndexedCbTarget::B>(address, bit_res(1, memory.read_cpu_byte(address)));
            break;
        case 129: // RES 0,(IX+d)->C
            write_indexed_cb_result<IndexedCbTarget::C>(address, bit_res(1, memory.read_cpu_byte(address)));
            break;
        case 130: // RES 0,(IX+d)->D
            write_indexed_cb_result<IndexedCbTarget::D>(address, bit_res(1, memory.read_cpu_byte(address)));
            break;
        case 131: // RES 0,(IX+d)->E
            write_indexed_cb_result<IndexedCbTarget::E>(address, bit_res(1, memory.read_cpu_byte(address)));
            break;
        case 132: // RES 0,(IX+d)->H
            write_indexed_cb_result<IndexedCbTarget::H>(address, bit_res(1, memory.read_cpu_byte(address)));
            break;
        case 133: // RES 0,(IX+d)->L
            write_indexed_cb_result<IndexedCbTarget::L>(address, bit_res(1, memory.read_cpu_byte(address)));
            break;
        case 134: // RES 0,(IX+d)
            write_indexed_cb_result<IndexedCbTarget::Memory>(address, bit_res(0x01, memory.read_cpu_byte(address)));
            break;
        case 135: // RES 0,(IX+d)->A
            write_indexed_cb_result<IndexedCbTarget::A>(address, bit_res(1, memory.read_cpu_byte(address)));
            break;
        case 136: // RES 1,(IX+d)->B
            write_indexed_cb_result<IndexedCbTarget::B>(address, bit_res(2, memory.read_cpu_byte(address)));
            break;
        case 137: // RES 1,(IX+d)->C
            write_indexed_cb_result<IndexedCbTarget::C>(address, bit_res(2, memory.read_cpu_byte(address)));
            break;
        case 138: // RES 1,(IX+d)->D
            write_indexed_cb_result<IndexedCbTarget::D>(address, bit_res(2, memory.read_cpu_byte(address)));
            break;
        case 139: // RES 1,(IX+d)->E
            write_indexed_cb_result<IndexedCbTarget::E>(address, bit_res(2, memory.read_cpu_byte(address)));
            break;
        case 140: // RES 1,(IX+d)->H
            write_indexed_cb_result<IndexedCbTarget::H>(address, bit_res(2, memory.read_cpu_byte(address)));
            break;
        case 141: // RES 1,(IX+d)->L
            write_indexed_cb_result<IndexedCbTarget::L>(address, bit_res(2, memory.read_cpu_byte(address)));
            break;
        case 142: // RES 1,(IX+d)
            write_indexed_cb_result<IndexedCbTarget::Memory>(address, bit_res(0x02, memory.read_cpu_byte(address)));
            break;
        case 143: // RES 1,(IX+d)->A
            write_indexed_cb_result<IndexedCbTarget::A>(address, bit_res(2, memory.read_cpu_byte(address)));
            break;
        case 144: // RES 2,(IX+d)->B
            write_indexed_cb_result<IndexedCbTarget::B>(address, bit_res(4, memory.read_cpu_byte(address)));
            break;
        case 145: // RES 2,(IX+d)->C
            write_indexed_cb_result<IndexedCbTarget::C>(address, bit_res(4, memory.read_cpu_byte(address)));
            break;
        case 146: // RES 2,(IX+d)->D
            write_indexed_cb_result<IndexedCbTarget::D>(address, bit_res(4, memory.read_cpu_byte(address)));
            break;
        case 147: // RES 2,(IX+d)->E
            write_indexed_cb_result<IndexedCbTarget::E>(address, bit_res(4, memory.read_cpu_byte(address)));
            break;
        case 148: // RES 2,(IX+d)->H
            write_indexed_cb_result<IndexedCbTarget::H>(address, bit_res(4, memory.read_cpu_byte(address)));
            break;
        case 149: // RES 2,(IX+d)->L
            write_indexed_cb_result<IndexedCbTarget::L>(address, bit_res(4, memory.read_cpu_byte(address)));
            break;
        case 150: // RES 2,(IX+d)
            write_indexed_cb_result<IndexedCbTarget::Memory>(address, bit_res(0x04, memory.read_cpu_byte(address)));
            break;
        case 151: // RES 2,(IX+d)->A
            write_indexed_cb_result<IndexedCbTarget::A>(address, bit_res(4, memory.read_cpu_byte(address)));
            break;
        case 152: // RES 3,(IX+d)->B
            write_indexed_cb_result<IndexedCbTarget::B>(address, bit_res(8, memory.read_cpu_byte(address)));
            break;
        case 153: // RES 3,(IX+d)->C
            write_indexed_cb_result<IndexedCbTarget::C>(address, bit_res(8, memory.read_cpu_byte(address)));
            break;
        case 154: // RES 3,(IX+d)->D
            write_indexed_cb_result<IndexedCbTarget::D>(address, bit_res(8, memory.read_cpu_byte(address)));
            break;
        case 155: // RES 3,(IX+d)->E
            write_indexed_cb_result<IndexedCbTarget::E>(address, bit_res(8, memory.read_cpu_byte(address)));
            break;
        case 156: // RES 3,(IX+d)->H
            write_indexed_cb_result<IndexedCbTarget::H>(address, bit_res(8, memory.read_cpu_byte(address)));
            break;
        case 157: // RES 3,(IX+d)->L
            write_indexed_cb_result<IndexedCbTarget::L>(address, bit_res(8, memory.read_cpu_byte(address)));
            break;
        case 158: // RES 3,(IX+d)
            write_indexed_cb_result<IndexedCbTarget::Memory>(address, bit_res(0x08, memory.read_cpu_byte(address)));
            break;
        case 159: // RES 3,(IX+d)->A
            write_indexed_cb_result<IndexedCbTarget::A>(address, bit_res(8, memory.read_cpu_byte(address)));
            break;
        case 160: // RES 4,(IX+d)->B
            write_indexed_cb_result<IndexedCbTarget::B>(address, bit_res(0x10, memory.read_cpu_byte(address)));
            break;
        case 161: // RES 4,(IX+d)->C
            write_indexed_cb_result<IndexedCbTarget::C>(address, bit_res(0x10, memory.read_cpu_byte(address)));
            break;
        case 162: // RES 4,(IX+d)->D
            write_indexed_cb_result<IndexedCbTarget::D>(address, bit_res(0x10, memory.read_cpu_byte(address)));
            break;
        case 163: // RES 4,(IX+d)->E
            write_indexed_cb_result<IndexedCbTarget::E>(address, bit_res(0x10, memory.read_cpu_byte(address)));
            break;
        case 164: // RES 4,(IX+d)->H
            write_indexed_cb_result<IndexedCbTarget::H>(address, bit_res(0x10, memory.read_cpu_byte(address)));
            break;
        case 165: // RES 4,(IX+d)->L
            write_indexed_cb_result<IndexedCbTarget::L>(address, bit_res(0x10, memory.read_cpu_byte(address)));
            break;
        case 166: // RES 4,(IX+d)
            write_indexed_cb_result<IndexedCbTarget::Memory>(address, bit_res(0x10, memory.read_cpu_byte(address)));
            break;
        case 167: // RES 4,(IX+d)->A
            write_indexed_cb_result<IndexedCbTarget::A>(address, bit_res(0x10, memory.read_cpu_byte(address)));
            break;
        case 168: // RES 5,(IX+d)->B
            write_indexed_cb_result<IndexedCbTarget::B>(address, bit_res(0x20, memory.read_cpu_byte(address)));
            break;
        case 169: // RES 5,(IX+d)->C
            write_indexed_cb_result<IndexedCbTarget::C>(address, bit_res(0x20, memory.read_cpu_byte(address)));
            break;
        case 170: // RES 5,(IX+d)->D
            write_indexed_cb_result<IndexedCbTarget::D>(address, bit_res(0x20, memory.read_cpu_byte(address)));
            break;
        case 171: // RES 5,(IX+d)->E
            write_indexed_cb_result<IndexedCbTarget::E>(address, bit_res(0x20, memory.read_cpu_byte(address)));
            break;
        case 172: // RES 5,(IX+d)->H
            write_indexed_cb_result<IndexedCbTarget::H>(address, bit_res(0x20, memory.read_cpu_byte(address)));
            break;
        case 173: // RES 5,(IX+d)->L
            write_indexed_cb_result<IndexedCbTarget::L>(address, bit_res(0x20, memory.read_cpu_byte(address)));
            break;
        case 174: // RES 5,(IX+d)
            write_indexed_cb_result<IndexedCbTarget::Memory>(address, bit_res(0x20, memory.read_cpu_byte(address)));
            break;
        case 175: // RES 5,(IX+d)->A
            write_indexed_cb_result<IndexedCbTarget::A>(address, bit_res(0x20, memory.read_cpu_byte(address)));
            break;
        case 176: // RES 6,(IX+d)->B
            write_indexed_cb_result<IndexedCbTarget::B>(address, bit_res(0x40, memory.read_cpu_byte(address)));
            break;
        case 177: // RES 6,(IX+d)->C
            write_indexed_cb_result<IndexedCbTarget::C>(address, bit_res(0x40, memory.read_cpu_byte(address)));
            break;
        case 178: // RES 6,(IX+d)->D
            write_indexed_cb_result<IndexedCbTarget::D>(address, bit_res(0x40, memory.read_cpu_byte(address)));
            break;
        case 179: // RES 6,(IX+d)->E
            write_indexed_cb_result<IndexedCbTarget::E>(address, bit_res(0x40, memory.read_cpu_byte(address)));
            break;
        case 180: // RES 6,(IX+d)->H
            write_indexed_cb_result<IndexedCbTarget::H>(address, bit_res(0x40, memory.read_cpu_byte(address)));
            break;
        case 181: // RES 6,(IX+d)->L
            write_indexed_cb_result<IndexedCbTarget::L>(address, bit_res(0x40, memory.read_cpu_byte(address)));
            break;
        case 182: // RES 6,(IX+d)
            write_indexed_cb_result<IndexedCbTarget::Memory>(address, bit_res(0x40, memory.read_cpu_byte(address)));
            break;
        case 183: // RES 6,(IX+d)->A
            write_indexed_cb_result<IndexedCbTarget::A>(address, bit_res(0x40, memory.read_cpu_byte(address)));
            break;
        case 184: // RES 7,(IX+d)->B
            write_indexed_cb_result<IndexedCbTarget::B>(address, bit_res(0x80, memory.read_cpu_byte(address)));
            break;
        case 185: // RES 7,(IX+d)->C
            write_indexed_cb_result<IndexedCbTarget::C>(address, bit_res(0x80, memory.read_cpu_byte(address)));
            break;
        case 186: // RES 7,(IX+d)->D
            write_indexed_cb_result<IndexedCbTarget::D>(address, bit_res(0x80, memory.read_cpu_byte(address)));
            break;
        case 187: // RES 7,(IX+d)->E
            write_indexed_cb_result<IndexedCbTarget::E>(address, bit_res(0x80, memory.read_cpu_byte(address)));
            break;
        case 188: // RES 7,(IX+d)->H
            write_indexed_cb_result<IndexedCbTarget::H>(address, bit_res(0x80, memory.read_cpu_byte(address)));
            break;
        case 189: // RES 7,(IX+d)->L
            write_indexed_cb_result<IndexedCbTarget::L>(address, bit_res(0x80, memory.read_cpu_byte(address)));
            break;
        case 190: // RES 7,(IX+d)
            write_indexed_cb_result<IndexedCbTarget::Memory>(address, bit_res(0x80, memory.read_cpu_byte(address)));
            break;
        case 191: // RES 7,(IX+d)->A
            write_indexed_cb_result<IndexedCbTarget::A>(address, bit_res(0x80, memory.read_cpu_byte(address)));
            break;
        case 192: // SET 0,(IX+d)->B
            write_indexed_cb_result<IndexedCbTarget::B>(address, bit_set(1, memory.read_cpu_byte(address)));
            break;
        case 193: // SET 0,(IX+d)->C
            write_indexed_cb_result<IndexedCbTarget::C>(address, bit_set(1, memory.read_cpu_byte(address)));
            break;
        case 194: // SET 0,(IX+d)->D
            write_indexed_cb_result<IndexedCbTarget::D>(address, bit_set(1, memory.read_cpu_byte(address)));
            break;
        case 195: // SET 0,(IX+d)->E
            write_indexed_cb_result<IndexedCbTarget::E>(address, bit_set(1, memory.read_cpu_byte(address)));
            break;
        case 196: // SET 0,(IX+d)->H
            write_indexed_cb_result<IndexedCbTarget::H>(address, bit_set(1, memory.read_cpu_byte(address)));
            break;
        case 197: // SET 0,(IX+d)->L
            write_indexed_cb_result<IndexedCbTarget::L>(address, bit_set(1, memory.read_cpu_byte(address)));
            break;
        case 198: // SET 0,(IX+d)
            write_indexed_cb_result<IndexedCbTarget::Memory>(address, bit_set(0x01, memory.read_cpu_byte(address)));
            break;
        case 199: // SET 0,(IX+d)->A
            write_indexed_cb_result<IndexedCbTarget::A>(address, bit_set(1, memory.read_cpu_byte(address)));
            break;
        case 200: // SET 1,(IX+d)->B
            write_indexed_cb_result<IndexedCbTarget::B>(address, bit_set(2, memory.read_cpu_byte(address)));
            break;
        case 201: // SET 1,(IX+d)->C
            write_indexed_cb_result<IndexedCbTarget::C>(address, bit_set(2, memory.read_cpu_byte(address)));
            break;
        case 202: // SET 1,(IX+d)->D
            write_indexed_cb_result<IndexedCbTarget::D>(address, bit_set(2, memory.read_cpu_byte(address)));
            break;
        case 203: // SET 1,(IX+d)->E
            write_indexed_cb_result<IndexedCbTarget::E>(address, bit_set(2, memory.read_cpu_byte(address)));
            break;
        case 204: // SET 1,(IX+d)->H
            write_indexed_cb_result<IndexedCbTarget::H>(address, bit_set(2, memory.read_cpu_byte(address)));
            break;
        case 205: // SET 1,(IX+d)->L
            write_indexed_cb_result<IndexedCbTarget::L>(address, bit_set(2, memory.read_cpu_byte(address)));
            break;
        case 206: // SET 1,(IX+d)
            write_indexed_cb_result<IndexedCbTarget::Memory>(address, bit_set(2, memory.read_cpu_byte(address)));
            break;
        case 207: // SET 1,(IX+d)->A
            write_indexed_cb_result<IndexedCbTarget::A>(address, bit_set(2, memory.read_cpu_byte(address)));
            break;
        case 208: // SET 2,(IX+d)->B
            write_indexed_cb_result<IndexedCbTarget::B>(address, bit_set(4, memory.read_cpu_byte(address)));
            break;
        case 209: // SET 2,(IX+d)->C
            write_indexed_cb_result<IndexedCbTarget::C>(address, bit_set(4, memory.read_cpu_byte(address)));
            break;
        case 210: // SET 2,(IX+d)->D
            write_indexed_cb_result<IndexedCbTarget::D>(address, bit_set(4, memory.read_cpu_byte(address)));
            break;
        case 211: // SET 2,(IX+d)->E
            write_indexed_cb_result<IndexedCbTarget::E>(address, bit_set(4, memory.read_cpu_byte(address)));
            break;
        case 212: // SET 2,(IX+d)->H
            write_indexed_cb_result<IndexedCbTarget::H>(address, bit_set(4, memory.read_cpu_byte(address)));
            break;
        case 213: // SET 2,(IX+d)->L
            write_indexed_cb_result<IndexedCbTarget::L>(address, bit_set(4, memory.read_cpu_byte(address)));
            break;
        case 214: // SET 2,(IX+d)
            write_indexed_cb_result<IndexedCbTarget::Memory>(address, bit_set(0x04, memory.read_cpu_byte(address)));
            break;
        case 215: // SET 2,(IX+d)->A
            write_indexed_cb_result<IndexedCbTarget::A>(address, bit_set(4, memory.read_cpu_byte(address)));
            break;
        case 216: // SET 3,(IX+d)->B
            write_indexed_cb_result<IndexedCbTarget::B>(address, bit_set(8, memory.read_cpu_byte(address)));
            break;
        case 217: // SET 3,(IX+d)->C
            write_indexed_cb_result<IndexedCbTarget::C>(address, bit_set(8, memory.read_cpu_byte(address)));
            break;
        case 218: // SET 3,(IX+d)->D
            write_indexed_cb_result<IndexedCbTarget::D>(address, bit_set(8, memory.read_cpu_byte(address)));
            break;
        case 219: // SET 3,(IX+d)->E
            write_indexed_cb_result<IndexedCbTarget::E>(address, bit_set(8, memory.read_cpu_byte(address)));
            break;
        case 220: // SET 3,(IX+d)->H
            write_indexed_cb_result<IndexedCbTarget::H>(address, bit_set(8, memory.read_cpu_byte(address)));
            break;
        case 221: // SET 3,(IX+d)->L
            write_indexed_cb_result<IndexedCbTarget::L>(address, bit_set(8, memory.read_cpu_byte(address)));
            break;
        case 222: // SET 3,(IX+d)
            write_indexed_cb_result<IndexedCbTarget::Memory>(address, bit_set(8, memory.read_cpu_byte(address)));
            break;
        case 223: // SET 3,(IX+d)->A
            write_indexed_cb_result<IndexedCbTarget::A>(address, bit_set(8, memory.read_cpu_byte(address)));
            break;
        case 224: // SET 4,(IX+d)->B
            write_indexed_cb_result<IndexedCbTarget::B>(address, bit_set(0x10, memory.read_cpu_byte(address)));
            break;
        case 225: // SET 4,(IX+d)->C
            write_indexed_cb_result<IndexedCbTarget::C>(address, bit_set(0x10, memory.read_cpu_byte(address)));
            break;
        case 226: // SET 4,(IX+d)->D
            write_indexed_cb_result<IndexedCbTarget::D>(address, bit_set(0x10, memory.read_cpu_byte(address)));
            break;
        case 227: // SET 4,(IX+d)->E
            write_indexed_cb_result<IndexedCbTarget::E>(address, bit_set(0x10, memory.read_cpu_byte(address)));
            break;
        case 228: // SET 4,(IX+d)->H
            write_indexed_cb_result<IndexedCbTarget::H>(address, bit_set(0x10, memory.read_cpu_byte(address)));
            break;
        case 229: // SET 4,(IX+d)->L
            write_indexed_cb_result<IndexedCbTarget::L>(address, bit_set(0x10, memory.read_cpu_byte(address)));
            break;
        case 230: // SET 4,(IX+d)
            write_indexed_cb_result<IndexedCbTarget::Memory>(address, bit_set(0x10, memory.read_cpu_byte(address)));
            break;
        case 231: // SET 4,(IX+d)->A
            write_indexed_cb_result<IndexedCbTarget::A>(address, bit_set(0x10, memory.read_cpu_byte(address)));
            break;
        case 232: // SET 5,(IX+d)->B
            write_indexed_cb_result<IndexedCbTarget::B>(address, bit_set(0x20, memory.read_cpu_byte(address)));
            break;
        case 233: // SET 5,(IX+d)->C
            write_indexed_cb_result<IndexedCbTarget::C>(address, bit_set(0x20, memory.read_cpu_byte(address)));
            break;
        case 234: // SET 5,(IX+d)->D
            write_indexed_cb_result<IndexedCbTarget::D>(address, bit_set(0x20, memory.read_cpu_byte(address)));
            break;
        case 235: // SET 5,(IX+d)->E
            write_indexed_cb_result<IndexedCbTarget::E>(address, bit_set(0x20, memory.read_cpu_byte(address)));
            break;
        case 236: // SET 5,(IX+d)->H
            write_indexed_cb_result<IndexedCbTarget::H>(address, bit_set(0x20, memory.read_cpu_byte(address)));
            break;
        case 237: // SET 5,(IX+d)->L
            write_indexed_cb_result<IndexedCbTarget::L>(address, bit_set(0x20, memory.read_cpu_byte(address)));
            break;
        case 238: // SET 5,(IX+d)
            write_indexed_cb_result<IndexedCbTarget::Memory>(address, bit_set(0x20, memory.read_cpu_byte(address)));
            break;
        case 239: // SET 5,(IX+d)->A
            write_indexed_cb_result<IndexedCbTarget::A>(address, bit_set(0x20, memory.read_cpu_byte(address)));
            break;
        case 240: // SET 6,(IX+d)->B
            write_indexed_cb_result<IndexedCbTarget::B>(address, bit_set(0x40, memory.read_cpu_byte(address)));
            break;
        case 241: // SET 6,(IX+d)->C
            write_indexed_cb_result<IndexedCbTarget::C>(address, bit_set(0x40, memory.read_cpu_byte(address)));
            break;
        case 242: // SET 6,(IX+d)->D
            write_indexed_cb_result<IndexedCbTarget::D>(address, bit_set(0x40, memory.read_cpu_byte(address)));
            break;
        case 243: // SET 6,(IX+d)->E
            write_indexed_cb_result<IndexedCbTarget::E>(address, bit_set(0x40, memory.read_cpu_byte(address)));
            break;
        case 244: // SET 6,(IX+d)->H
            write_indexed_cb_result<IndexedCbTarget::H>(address, bit_set(0x40, memory.read_cpu_byte(address)));
            break;
        case 245: // SET 6,(IX+d)->L
            write_indexed_cb_result<IndexedCbTarget::L>(address, bit_set(0x40, memory.read_cpu_byte(address)));
            break;
        case 246: // SET 6,(IX+d)
            write_indexed_cb_result<IndexedCbTarget::Memory>(address, bit_set(0x40, memory.read_cpu_byte(address)));
            break;
        case 247: // SET 6,(IX+d)->A
            write_indexed_cb_result<IndexedCbTarget::A>(address, bit_set(0x40, memory.read_cpu_byte(address)));
            break;
        case 248: // SET 7,(IX+d)->B
            write_indexed_cb_result<IndexedCbTarget::B>(address, bit_set(0x80, memory.read_cpu_byte(address)));
            break;
        case 249: // SET 7,(IX+d)->C
            write_indexed_cb_result<IndexedCbTarget::C>(address, bit_set(0x80, memory.read_cpu_byte(address)));
            break;
        case 250: // SET 7,(IX+d)->D
            write_indexed_cb_result<IndexedCbTarget::D>(address, bit_set(0x80, memory.read_cpu_byte(address)));
            break;
        case 251: // SET 7,(IX+d)->E
            write_indexed_cb_result<IndexedCbTarget::E>(address, bit_set(0x80, memory.read_cpu_byte(address)));
            break;
        case 252: // SET 7,(IX+d)->H
            write_indexed_cb_result<IndexedCbTarget::H>(address, bit_set(0x80, memory.read_cpu_byte(address)));
            break;
        case 253: // SET 7,(IX+d)->L
            write_indexed_cb_result<IndexedCbTarget::L>(address, bit_set(0x80, memory.read_cpu_byte(address)));
            break;
        case 254: // SET 7,(IX+d)
            write_indexed_cb_result<IndexedCbTarget::Memory>(address, bit_set(0x80, memory.read_cpu_byte(address)));
            break;
        case 255: // SET 7,(IX+d)->A
            write_indexed_cb_result<IndexedCbTarget::A>(address, bit_set(0x80, memory.read_cpu_byte(address)));
            break;
    }
}
