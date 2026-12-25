#ifndef _PSG8912_HPP_
#define _PSG8912_HPP_

#include "Types.hpp"
#include "Interface.hpp"
#include "Printer.hpp"
#include "Tape.hpp"
#include "Exception.hpp"

#include <array>

class PSG8912Exception : public Exception {
public:
    PSG8912Exception(const char *msg) : Exception(msg) { }
    PSG8912Exception(const std::string& msg) : Exception(msg) { }
};

class PSG8912 {
    friend class CPC;

public:
    PSG8912(Interface& interface, Printer& printer, Tape& tape);

protected:
    void init();
    void reset();
    void ay_write_reg(byte reg, byte value);
    void update_states(int t_states);
    void rewind_buffer();

private:
    PSG8912(const PSG8912&) = delete;
    PSG8912& operator=(const PSG8912&) = delete;

    struct Channel {
        int tone_period;
        int tone_elapsed;
        int tone_output;
        int tone_bypass;
        int noise_bypass;
        int fixed_level;
        int envelope_mask;
        std::array<int, 16> left;
        std::array<int, 16> right;
    };

    Interface& interface;
    Printer& printer;
    Tape& tape;
    byte *buf = nullptr;
    byte *buf_ptr = nullptr;
    int buf_size = 0;

    int64_t sample_period; // Host T-states per PCM sample in 32.32 fixed point.
    int64_t sample_phase = 0;
    int64_t sample_tick_budget;
    int64_t ticks_per_sample;
    using RenderSample = void (PSG8912::*)();
    RenderSample render_sample = &PSG8912::discard_sample;

    byte psg_control = 0;
    byte selected_register = 0;
    std::array<byte, 16> ay_registers{};
    std::array<Channel, 3> psg_channels{};
    int noise_period;
    int noise_elapsed;
    dword noise_shift_register;
    int envelope_period;
    int envelope_elapsed;
    const byte *envelope_levels;
    int envelope_position;
    int envelope_last_position;
    int envelope_repeat_position;
    int envelope_level;
    int tape_level;
    std::array<int, 256> digiblaster_levels;

    byte ay_read_reg(byte reg, byte port_a_inputs = 0xff) const;
    bool ay_port_a_is_input() const;
    void configure_channel(unsigned index);
    void restart_envelope(byte shape);
    void build_output_levels(bool stereo, int bits);

    static void advance_tone(Channel& channel);
    void clock_generators();
    template <bool Stereo>
    void mix_channel(const Channel& channel, int noise_gate, int& left, int& right) const;
    template <int Bits, bool Stereo>
    void render_pcm_sample();
    void discard_sample() { }
};

#endif
