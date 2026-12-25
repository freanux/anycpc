#include "PSG8912.hpp"
#include "CpcClock.hpp"

#include <cmath>
#include <cstring>

namespace {

constexpr int GeneratorClockDivider = 8;
constexpr int64_t SampleUnit = int64_t{1} << 32;

constexpr byte NoisePeriod = 6;
constexpr byte Mixer = 7;
constexpr byte LevelA = 8;
constexpr byte EnvelopeFine = 11;
constexpr byte EnvelopeCoarse = 12;
constexpr byte EnvelopeShape = 13;
constexpr byte PortA = 14;
constexpr byte PortB = 15;

constexpr byte PortAOutput = 1 << 6;
constexpr byte PortBOutput = 1 << 7;
constexpr byte UseEnvelope = 1 << 4;

constexpr std::array<byte, 16> RegisterMasks = {
    0xff, 0x0f, 0xff, 0x0f, 0xff, 0x0f, 0x1f, 0xff,
    0x1f, 0x1f, 0x1f, 0xff, 0xff, 0x0f, 0xff, 0xff
};

// Relative DAC voltages measured on a CPC by Grim and Zik, as listed in
// CPCWiki's PSG article. Keep the measured curve separate from the output mix.
constexpr std::array<unsigned, 16> DacLevels = {
    0, 231, 695, 1158, 2084, 2779, 4168, 6716, 8105, 13200, 18294, 24315, 32189, 40757, 52799, 65535
};

constexpr int DacSteps = 16;
constexpr int ClocksPerRamp = 2 * DacSteps;
constexpr byte Hold = 1 << 0;
constexpr byte Alternate = 1 << 1;
constexpr byte Attack = 1 << 2;
constexpr byte Continue = 1 << 3;

struct Envelope {
    std::array<byte, 2 * ClocksPerRamp> levels{};
    int last_position;
    int repeat_position;
};

// General Instrument PSG Data Manual, section 3.5 and figures 7–8.
// One 16-level ramp lasts 32 envelope divider clocks at CLK/8.
constexpr auto Envelopes = [] {
    std::array<Envelope, 16> programs{};
    for (unsigned shape = 0; shape < programs.size(); ++shape) {
        auto& program = programs[shape];
        const bool continuous = shape & Continue;
        const bool attack = shape & Attack;
        const bool alternate = shape & Alternate;
        const bool hold = !continuous || (shape & Hold);
        const byte terminal_level = continuous && (attack != alternate) ? DacSteps - 1 : 0;
        for (int level = 0; level < DacSteps; ++level) {
            const byte ascending = static_cast<byte>(level);
            const byte descending = static_cast<byte>(DacSteps - 1 - level);
            const byte first = attack ? ascending : descending;
            const byte second = (attack != alternate) ? ascending : descending;
            program.levels[2 * level] = first;
            program.levels[2 * level + 1] = first;
            program.levels[ClocksPerRamp + 2 * level] = hold ? terminal_level : second;
            program.levels[ClocksPerRamp + 2 * level + 1] = hold ? terminal_level : second;
        }
        program.last_position = hold ? ClocksPerRamp : 2 * ClocksPerRamp - 1;
        program.repeat_position = hold ? ClocksPerRamp : 0;
    }
    return programs;
}();

} // namespace

PSG8912::PSG8912(Interface& interface, Printer& printer, Tape& tape)
    : interface(interface), printer(printer), tape(tape)
{ }

void PSG8912::init() {
    const int count = interface.get_channels();
    const int bits = interface.get_bits();
    const int frequency = interface.get_frequency();
    if ((count != 1 && count != 2) || (bits != 8 && bits != 16) ||
        frequency <= 0 || frequency > CpcClock::PsgHz / GeneratorClockDivider) {
        throw PSG8912Exception("Invalid sound settings.");
    }

    if (bits == 8) {
        render_sample = count == 2 ? &PSG8912::render_pcm_sample<8, true> : &PSG8912::render_pcm_sample<8, false>;
    } else {
        render_sample = count == 2 ? &PSG8912::render_pcm_sample<16, true> : &PSG8912::render_pcm_sample<16, false>;
    }
    build_output_levels(count == 2, bits);
    buf = interface.get_wave_buffer();
    rewind_buffer();
    reset();
}

void PSG8912::reset() {
    ay_registers.fill(0);
    for (unsigned i = 0; i < psg_channels.size(); ++i) {
        psg_channels[i].tone_elapsed = 0;
        psg_channels[i].tone_output = 0;
        configure_channel(i);
    }
    noise_period = 2;
    noise_elapsed = 0;
    noise_shift_register = 1;
    envelope_period = 0;
    restart_envelope(0);
    envelope_position = envelope_last_position;
    envelope_level = 0;

    psg_control = 0;
    selected_register = 0;
    sample_period = std::llround(static_cast<double>(CpcClock::PlaybackCpuHz) / interface.get_frequency() * SampleUnit);
    ticks_per_sample = std::llround(static_cast<double>(CpcClock::PsgHz) / CpcClock::PlaybackCpuHz /
                                   GeneratorClockDivider * static_cast<double>(sample_period));
    sample_tick_budget = ticks_per_sample;
}

void PSG8912::update_states(int t_states) {
    sample_phase += t_states * SampleUnit;
    // Accept the whole T-state boundary and carry the fractional overshoot.
    if ((sample_phase >> 32) >= (sample_period >> 32)) {
        sample_phase -= sample_period;
        (this->*render_sample)();
    }
}

void PSG8912::rewind_buffer() {
    buf_ptr = buf;
    buf_size = 0;
}

bool PSG8912::ay_port_a_is_input() const {
    return (ay_registers[Mixer] & PortAOutput) == 0;
}

byte PSG8912::ay_read_reg(byte reg, byte port_a_inputs) const {
    if (reg == PortA) {
        return ay_port_a_is_input() ? port_a_inputs : port_a_inputs & ay_registers[PortA];
    }
    if (reg == PortB && (ay_registers[Mixer] & PortBOutput) == 0) {
        return 0xff; // Internal latch, no external port B pins on the AY-3-8912.
    }
    return ay_registers[reg];
}

void PSG8912::ay_write_reg(byte reg, byte value) {
    if (reg >= ay_registers.size()) {
        return;
    }
    value &= RegisterMasks[reg];
    ay_registers[reg] = value;
    if (reg < NoisePeriod) {
        configure_channel(reg / 2);
    } else if (reg == NoisePeriod) {
        noise_period = value == 0 ? 2 : 2 * value;
    } else if (reg == Mixer) {
        for (unsigned i = 0; i < psg_channels.size(); ++i) {
            configure_channel(i);
        }
    } else if (reg < EnvelopeFine) {
        configure_channel(reg - LevelA);
    } else if (reg <= EnvelopeCoarse) {
        envelope_period = ay_registers[EnvelopeFine] | (ay_registers[EnvelopeCoarse] << 8);
    } else if (reg == EnvelopeShape) {
        restart_envelope(value);
    }
}

void PSG8912::configure_channel(unsigned index) {
    auto& channel = psg_channels[index];
    const byte mixer = ay_registers[Mixer];
    const byte level = ay_registers[LevelA + index];
    const bool envelope = (level & UseEnvelope) != 0;
    channel.tone_period = ay_registers[2 * index] | (ay_registers[2 * index + 1] << 8);
    // Keep the CPC output approximation for inaudible fixed-level tone periods.
    channel.tone_bypass = ((mixer >> index) & 1) || (!envelope && channel.tone_period <= 4);
    channel.noise_bypass = (mixer >> (index + 3)) & 1;
    channel.fixed_level = envelope ? 0 : (level & 0x0f);
    channel.envelope_mask = envelope ? -1 : 0;
}

void PSG8912::restart_envelope(byte shape) {
    const auto& program = Envelopes[shape];
    envelope_levels = program.levels.data();
    envelope_last_position = program.last_position;
    envelope_repeat_position = program.repeat_position;
    envelope_position = 0;
    envelope_elapsed = 0;
}

void PSG8912::advance_tone(Channel& channel) {
    if (++channel.tone_elapsed >= channel.tone_period) {
        channel.tone_elapsed = 0;
        channel.tone_output ^= 1;
    }
}

void PSG8912::clock_generators() {
    advance_tone(psg_channels[0]);
    advance_tone(psg_channels[1]);
    advance_tone(psg_channels[2]);

    // The noise divider runs at CLK/16. Keep its half-clock phase when R6 changes.
    ++noise_elapsed;
    if (noise_elapsed >= noise_period && !(noise_elapsed & 1)) {
        noise_elapsed = 0;
        // Observed AY-family feedback taps 0 and 3, with the serial input at bit 16.
        const dword input = (noise_shift_register ^ (noise_shift_register >> 3)) & 1;
        noise_shift_register = (noise_shift_register >> 1) | (input << 16);
    }

    if (envelope_elapsed == 0) {
        envelope_level = envelope_levels[envelope_position];
        envelope_position = envelope_position == envelope_last_position ? envelope_repeat_position : envelope_position + 1;
    }
    if (++envelope_elapsed >= envelope_period) {
        envelope_elapsed = 0;
    }
}

template <bool Stereo>
inline void PSG8912::mix_channel(const Channel& channel, int noise_gate, int& left, int& right) const {
    const int tone_enabled = channel.tone_output | channel.tone_bypass;
    const int noise_enabled = noise_gate | channel.noise_bypass;
    const int gate_mask = -(tone_enabled & noise_enabled);
    const int level = channel.fixed_level | (envelope_level & channel.envelope_mask);
    left += channel.left[level] & gate_mask;
    if constexpr (Stereo) {
        right += channel.right[level] & gate_mask;
    }
}

template <int Bits, bool Stereo>
void PSG8912::render_pcm_sample() {
    const int ticks = static_cast<int>(sample_tick_budget >> 32);
    sample_tick_budget = (sample_tick_budget & (SampleUnit - 1)) + ticks_per_sample;

    // The tape and printer inputs cannot change during this synchronous render.
    const int auxiliary = ((tape.ear_bit != 0) + (tape.tape_wr != 0)) * tape_level +
                          (printer.digiblaster ? digiblaster_levels[printer.printer_value] : 0);
    int left = auxiliary * ticks;
    int right = left;
    for (int tick = 0; tick < ticks; ++tick) {
        clock_generators();
        // The mixer consumes the complementary serial output to preserve the
        // CPC model's noise phase. The AY-3-8912 reset output is undocumented.
        const int noise_gate = 1 ^ (noise_shift_register & 1);
        mix_channel<Stereo>(psg_channels[0], noise_gate, left, right);
        mix_channel<Stereo>(psg_channels[1], noise_gate, left, right);
        mix_channel<Stereo>(psg_channels[2], noise_gate, left, right);
    }

    if constexpr (Bits == 16) {
        const int16_t left_sample = static_cast<int16_t>(left / ticks);
        std::memcpy(buf_ptr, &left_sample, sizeof(left_sample));
        if constexpr (Stereo) {
            const int16_t right_sample = static_cast<int16_t>(right / ticks);
            std::memcpy(buf_ptr + sizeof(left_sample), &right_sample, sizeof(right_sample));
        }
    } else {
        buf_ptr[0] = static_cast<byte>(128 + left / ticks);
        if constexpr (Stereo) {
            buf_ptr[1] = static_cast<byte>(128 + right / ticks);
        }
    }

    constexpr int sample_bytes = (Bits / 8) * (Stereo ? 2 : 1);
    buf_ptr += sample_bytes;
    buf_size += sample_bytes;
}

void PSG8912::build_output_levels(bool stereo, int bits) {
    const int pcm_peak = bits == 8 ? 127 : 32767;
    // Reserve headroom for the CPC tape and external DAC paths.
    const int psg_peak = pcm_peak * 5 / 8;
    const int external_dac_peak = pcm_peak * 3 / 8;
    tape_level = -(pcm_peak / 12);

    // CPC6128 chassis schematic, R117–R120. The stereo jack's side channel
    // feeds through 10 kΩ and the center through 22 kΩ. The speaker mixes A/B/C equally.
    constexpr std::array<int, 3> LeftConductance = {11, 5, 0};
    constexpr std::array<int, 3> RightConductance = {0, 5, 11};
    const uint64_t output_scale = DacLevels.back() * (stereo ? 16 : 3);
    for (unsigned i = 0; i < psg_channels.size(); ++i) {
        const int left_conductance = stereo ? LeftConductance[i] : 1;
        for (unsigned level = 0; level < DacLevels.size(); ++level) {
            const uint64_t peak = static_cast<uint64_t>(psg_peak) * DacLevels[level];
            psg_channels[i].left[level] = static_cast<int>((peak * left_conductance + output_scale / 2) / output_scale);
            psg_channels[i].right[level] = static_cast<int>((peak * RightConductance[i] + output_scale / 2) / output_scale);
        }
    }
    for (unsigned value = 0; value < digiblaster_levels.size(); ++value) {
        digiblaster_levels[value] = -static_cast<int>((external_dac_peak * (255 - value) + 127) / 255);
    }
}
