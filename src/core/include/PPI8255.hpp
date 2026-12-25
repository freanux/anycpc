#ifndef _PPI8255_HPP_
#define _PPI8255_HPP_

#include "Types.hpp"

class PPI8255 {
    friend class CPC;

private:
    bool port_a_is_output() const { return !(control_byte & 0x10); }
    bool port_c_lower_is_output() const { return !(control_byte & 0x01); }
    bool port_c_upper_is_output() const { return !(control_byte & 0x08); }
    void write_mode(byte value);
    void write_port_c_bit(byte value);

    PPI8255(const PPI8255&);
    PPI8255& operator=(const PPI8255&);

public:
    PPI8255();

protected:
    void reset();

private:
    int control_byte;
    int port_a;
    int port_b;
    int port_c;
};

#endif
