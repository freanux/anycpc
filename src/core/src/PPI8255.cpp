#include "PPI8255.hpp"

PPI8255::PPI8255() {
    reset();
}

void PPI8255::reset() {
    control_byte = port_a = port_b = port_c = 0;
}

void PPI8255::write_mode(byte value) {
    control_byte = value;
    port_a = 0;
    port_b = 0;
    port_c = 0;
}

void PPI8255::write_port_c_bit(byte value) {
    const int mask = 1 << ((value >> 1) & 7);
    if (value & 1) {
        port_c |= mask;
    } else {
        port_c &= ~mask;
    }
}
