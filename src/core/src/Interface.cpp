#include "Interface.hpp"

Interface::Interface()
    : frequency(22050), channels(2), bits(8), wave_buffer(0) { }

Interface::~Interface() { }

int Interface::get_frequency() const {
    return frequency;
}

int Interface::get_channels() const {
    return channels;
}

int Interface::get_bits() const {
    return bits;
}

byte *Interface::get_wave_buffer() const {
    return wave_buffer;
}
