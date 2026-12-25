#include "Tape.hpp"
#include "CpcClock.hpp"

#include <cstring>
#include <limits>
#include <optional>
#include <utility>

const int Tape::TapeVolume = 32;
const int Tape::EarBitLevelLow = 0;
const int Tape::EarBitLevelHigh = 128;

Tape::Tape()
    : current_block(0), data_len(0),
      deck_state_changed(0), cycle_adjust(0), ms_to_cycles(0), add_pause(true)
{
    cycle_adjust = new int[65536];
    memset(cycle_adjust, 0, sizeof(int) * 65536);
    ms_to_cycles = new int[65536];
    memset(ms_to_cycles, 0, sizeof(int) * 65536);

    constexpr int CdtReferenceHz = 3'500'000;
    constexpr double cdt_clock_ratio = static_cast<double>(CpcClock::NominalCpuHz) / CdtReferenceHz;
    for (int i = 0; i < 65536; i++) {
        cycle_adjust[i] = i * cdt_clock_ratio;
        ms_to_cycles[i] = i * (CpcClock::NominalCpuHz / 1000);
    }

    int b = 1;
    for (int i = 0; i < 8; i++) {
        cdt.last_bit_masks[i] = b;
        b <<= 2;
    }

    memset(&cdt, 0, sizeof(cdt));
    reset();
}

Tape::~Tape() {
    eject_tape();
    delete[] cycle_adjust;
    delete[] ms_to_cycles;
}

namespace {

constexpr byte EndOfTape = 0xfe;
constexpr size_t CdtHeaderSize = 10;

std::string tape_block_type_name(byte block_id)
{
    switch (block_id) {
        case 0x10: return "Standard speed data block";
        case 0x11: return "Turbo loading data block";
        case 0x12: return "Pure tone";
        case 0x13: return "Sequence of pulses";
        case 0x14: return "Pure data block";
        case 0x15: return "Direct recording";
        case 0x16: return "C64 ROM type data block";
        case 0x17: return "C64 turbo data block";
        case 0x20: return "Pause/stop tape";
        case 0x21: return "Group start";
        case 0x22: return "Group end";
        case 0x23: return "Jump to block";
        case 0x24: return "Loop start";
        case 0x25: return "Loop end";
        case 0x26: return "Call sequence";
        case 0x27: return "Return from sequence";
        case 0x28: return "Select block";
        case 0x2a: return "Stop tape if in 48K mode";
        case 0x30: return "Text description";
        case 0x31: return "Message block";
        case 0x32: return "Archive info";
        case 0x33: return "Hardware type";
        case 0x34: return "Emulation info";
        case 0x35: return "Custom info block";
        case 0x40: return "Snapshot block";
        case 0x5a: return "Block merge marker";
        case 0xfe: return "End of tape";
        default: return "Unknown block";
    }
}
constexpr int FirstDataBitMask = 0x80;
constexpr int PulsesPerDataBit = 2;
constexpr byte DirectRecording = 0x15;
constexpr int DirectRecordingHeaderSize = 8; // Excludes the block ID.

int signed_block_displacement(int encoded_offset) {
    return encoded_offset < 32768 ? encoded_offset : encoded_offset - 65536;
}

std::uint64_t read_cdt_length(const byte* body, size_t remaining, size_t offset, size_t width) {
    if (offset + width > remaining) {
        throw TapeException("Truncated CDT block header.");
    }
    std::uint64_t value = 0;
    for (size_t index = 0; index < width; index++) {
        value |= std::uint64_t{body[offset + index]} << (8 * index);
    }
    return value;
}

std::optional<std::uint64_t> known_cdt_block_body_size(byte id, const byte* body, size_t remaining) {
    const auto read_length = [&](size_t offset, size_t width) {
        return read_cdt_length(body, remaining, offset, width);
    };

    switch (id) {
        case 0x10: return 4 + read_length(2, 2);
        case 0x11: return 18 + read_length(15, 3);
        case 0x12: return 4;
        case 0x13: return 1 + 2 * read_length(0, 1);
        case 0x14: return 10 + read_length(7, 3);
        case DirectRecording: {
            const auto sample_bytes = read_length(5, 3);
            const auto last_byte_bits = read_length(4, 1);
            if (sample_bytes == 0 || last_byte_bits < 1 || last_byte_bits > 8 || read_length(0, 2) == 0) {
                throw TapeException("Invalid CDT Direct Recording block.");
            }
            return DirectRecordingHeaderSize + sample_bytes;
        }
        case 0x20: return 2;
        case 0x21: return 1 + read_length(0, 1);
        case 0x22: return 0;
        case 0x23: return 2;
        case 0x24: return 2;
        case 0x25: return 0;
        case 0x26: return 2 + 2 * read_length(0, 2);
        case 0x27: return 0;
        case 0x28: return 2 + read_length(0, 2);
        case 0x2a: return 4;
        case 0x30: return 1 + read_length(0, 1);
        case 0x31: return 2 + read_length(1, 1);
        case 0x32: return 2 + read_length(0, 2);
        case 0x33: return 1 + 3 * read_length(0, 1);
        case 0x34: return 8;
        case 0x35: return 20 + read_length(16, 4);
        case 0x40: return 4 + read_length(1, 3);
        case 0x5a: return 9;
        case EndOfTape:
        case 0xff: return 0;
        default: return std::nullopt;
    }
}

} // namespace

std::vector<Tape::TapeBlock> Tape::index_blocks(const byte* image, size_t image_size) {
    std::vector<TapeBlock> index;
    for (size_t offset = 0; offset < image_size;) {
        const byte id = image[offset];
        const size_t remaining = image_size - offset - 1;
        const byte* body = image + offset + 1;
        const auto known_size = known_cdt_block_body_size(id, body, remaining);
        const auto body_size = known_size ? *known_size : 4 + read_cdt_length(body, remaining, 0, 4);
        if (body_size > remaining) {
            if (known_size) {
                throw TapeException("Truncated CDT block.");
            }
            // Preserve the end position for old images with an unrecognized trailer.
            index.push_back({id, static_cast<int>(offset), static_cast<int>(remaining) + 1});
            return index;
        }
        const int length = static_cast<int>(body_size) + 1;
        index.push_back({id, static_cast<int>(offset), length});
        offset += length;
    }
    index.push_back({EndOfTape, static_cast<int>(image_size), 1});
    return index;
}

void Tape::insert_tape(const DataReader& data) {
    eject_tape();

    byte header[CdtHeaderSize + 1];
    const size_t file_size = data.get_size();
    if (file_size < sizeof(header) || data.read(header, sizeof(header)) != sizeof(header) ||
        memcmp(header, "ZXTape!", 7)) {
        throw TapeException("Wrong file type.");
    }

    const bool create_pause = header[CdtHeaderSize] != 0x20 && add_pause;
    const size_t start_offset = create_pause ? 3 : 0;
    const size_t data_size = file_size - CdtHeaderSize;
    if (data_size > static_cast<size_t>(std::numeric_limits<int>::max()) - start_offset - 1) {
        throw TapeException("CDT image is too large.");
    }
    const size_t image_size = start_offset + data_size;
    auto new_image = std::make_unique<byte[]>(image_size + 1);
    data.set(CdtHeaderSize);
    if (data.read(new_image.get() + start_offset, data_size) != data_size) {
        throw TapeException("Could not read CDT image.");
    }
    new_image[image_size] = EndOfTape;

    if (create_pause) {
        new_image[0] = 0x20;
        new_image[1] = 0x00;
        new_image[2] = 0x0a;
    }

    blocks = index_blocks(new_image.get(), image_size);
    image = std::move(new_image);
    rewind_tape();
}

bool Tape::is_tape_inserted() const {
    return image != nullptr;
}

bool Tape::is_play_pressed() const {
    return tape_playing;
}

bool Tape::is_tape_motor_on() const {
    return motor_on;
}

bool Tape::is_tape_ear_high() const {
    return ear_bit != 0;
}

int Tape::tape_block_count() const {
    return static_cast<int>(blocks.size());
}

std::string Tape::tape_block_description(int block, byte block_id)
{
    const char digits[] = "0123456789ABCDEF";
    return std::to_string(block + 1) + " - (" +
        digits[block_id >> 4] + digits[block_id & 0x0f] + "): " +
        tape_block_type_name(block_id);
}

byte Tape::tape_block_id(int block_index) const {
    return blocks.at(block_index).id;
}

int Tape::tape_current_block() const {
    return current_block;
}

int Tape::tape_debugger_block_length() const {
    return data_len;
}

void Tape::seek_tape_block(int block_index) {
    if (block_index >= 0 && block_index < tape_block_count()) {
        call_sequence = {};
        select_tape_block(block_index);
    }
}

void Tape::reset() {
    ear_bit = EarBitLevelLow;
    motor_on = 0;
    tape_playing = 0;
    tape_wr = 0;
}

void Tape::update_states(int t_states) {
    if (motor_on && tape_playing) {
        cdt.pending_t_states += t_states;
        while (cdt.pending_t_states >= cdt.interval_t_states) {
            cdt.pending_t_states -= cdt.interval_t_states;
            switch (cdt.block_id) {
                case 0x10:
                case 0x11:
                case 0x14:
                    advance_pulse_data_block();
                    break;

                case 0x12:
                    ear_bit ^= EarBitLevelHigh;
                    if (cdt.tone_pulse_index < cdt.pulse_count) {
                        cdt.interval_t_states = cdt.pulse_t_states;
                        cdt.tone_pulse_index++;
                    } else {
                        select_tape_block(current_block + 1);
                    }
                    break;

                case 0x13:
                    ear_bit ^= EarBitLevelHigh;
                    if (cdt.sequence_pulses_scheduled < cdt.pulse_count) {
                        cdt.pulse_t_states = cycle_adjust[
                            image[cdt.next_pulse_offset] + (image[cdt.next_pulse_offset + 1] * 256)];
                        cdt.interval_t_states = cdt.pulse_t_states;
                        cdt.next_pulse_offset += 2;
                        cdt.sequence_pulses_scheduled++;
                    } else {
                        select_tape_block(current_block + 1);
                    }
                    break;

                case DirectRecording:
                    advance_direct_recording();
                    break;

                case EndOfTape:
                    ear_bit = EarBitLevelLow;
                    tape_playing = 0;
                    break;

                default:
                    select_tape_block(current_block + 1);
                    break;
            }
        }
    }
}

void Tape::advance_pulse_data_block() {
    switch (cdt.phase) {
        case PlaybackPhase::Pilot:
            ear_bit ^= EarBitLevelHigh;
            if (cdt.tone_pulse_index < cdt.pulse_count) {
                cdt.interval_t_states = cdt.pulse_t_states;
                cdt.tone_pulse_index++;
            } else {
                cdt.tone_pulse_index = 0;
                cdt.phase = PlaybackPhase::Sync1;
                cdt.interval_t_states = cdt.sync1_t_states;
            }
            break;

        case PlaybackPhase::Sync1:
            ear_bit ^= EarBitLevelHigh;
            cdt.phase = PlaybackPhase::Sync2;
            cdt.interval_t_states = cdt.sync2_t_states;
            break;

        case PlaybackPhase::Sync2:
            ear_bit ^= EarBitLevelHigh;
            cdt.phase = PlaybackPhase::Data;
            cdt.data_byte_offset = cdt.data_start_offset;
            cdt.interval_t_states = data_pulse_t_states(FirstDataBitMask);
            cdt.bit_pulses_remaining = PulsesPerDataBit;
            cdt.bit_mask = FirstDataBitMask;
            cdt.last_bit_mask = 1; // The first byte after sync starts with a full-byte mask.
            break;

        case PlaybackPhase::Data:
            ear_bit ^= EarBitLevelHigh;
            cdt.bit_pulses_remaining--;
            if (!cdt.bit_pulses_remaining) {
                if (!advance_data_bit()) {
                    finish_data_block();
                    break;
                }
                cdt.bit_pulses_remaining = PulsesPerDataBit;
            }
            cdt.interval_t_states = data_pulse_t_states(cdt.bit_mask);
            break;

        case PlaybackPhase::Pause:
            select_tape_block(current_block + 1);
            break;

        case PlaybackPhase::BlockStart:
        case PlaybackPhase::RecordingPauseEdge:
            break;
    }
}

void Tape::advance_direct_recording() {
    if (cdt.phase == PlaybackPhase::RecordingPauseEdge) {
        ear_bit = EarBitLevelLow;
        cdt.interval_t_states = cdt.pause_t_states - ms_to_cycles[1];
        cdt.phase = PlaybackPhase::Pause;
    } else if (cdt.phase == PlaybackPhase::Pause) {
        select_tape_block(current_block + 1);
    } else if (advance_data_bit()) {
        ear_bit = data_bit_is_high(cdt.bit_mask) ? EarBitLevelHigh : EarBitLevelLow;
        cdt.interval_t_states = cdt.sample_t_states;
    } else if (cdt.pause_t_states == 0) {
        select_tape_block(current_block + 1);
    } else if (ear_bit == EarBitLevelLow) {
        // Close the final low pulse with one millisecond high, inside the pause.
        ear_bit = EarBitLevelHigh;
        cdt.interval_t_states = ms_to_cycles[1];
        cdt.phase = PlaybackPhase::RecordingPauseEdge;
    } else {
        ear_bit = EarBitLevelLow;
        cdt.interval_t_states = cdt.pause_t_states;
        cdt.phase = PlaybackPhase::Pause;
    }
}

bool Tape::advance_data_bit() {
    if (cdt.bit_mask > cdt.last_bit_mask) {
        cdt.bit_mask /= 2;
        return true;
    }
    cdt.data_byte_offset++;
    if (cdt.data_byte_offset >= cdt.data_end_offset) {
        return false;
    }

    cdt.last_bit_mask = last_mask_for_data_byte();
    cdt.bit_mask = FirstDataBitMask;
    return true;
}

int Tape::last_mask_for_data_byte() const {
    if (cdt.data_byte_offset != cdt.data_end_offset - 1) {
        return 1;
    }
    const int unused_bits = 8 - cdt.last_byte_used_bits;
    if (cdt.block_id == DirectRecording) {
        return 1 << unused_bits;
    }
    return cdt.last_bit_masks[unused_bits];
}

bool Tape::data_bit_is_high(int mask) const {
    return (image[cdt.data_byte_offset] & mask) != 0;
}

int Tape::data_pulse_t_states(int mask) const {
    return data_bit_is_high(mask) ? cdt.one_bit_pulse_t_states : cdt.zero_bit_pulse_t_states;
}

void Tape::finish_data_block() {
    if (cdt.pause_t_states > 0) {
        cdt.interval_t_states = cdt.pause_t_states;
        cdt.phase = PlaybackPhase::Pause;
    } else {
        cdt.phase = PlaybackPhase::Pilot;
        select_tape_block(current_block + 1);
    }
}

void Tape::eject_tape() {
    stop_tape();
    image.reset();
    blocks.clear();
    call_sequence = {};
    deck_state_changed = 1;
}

void Tape::rewind_tape() {
    stop_tape();
    call_sequence = {};
    if (is_tape_inserted()) {
        select_tape_block(0);
    }
}

void Tape::start_tape() {
    tape_playing = 1;
    ear_bit = EarBitLevelLow;
    if (is_tape_inserted() && cdt.block_id == DirectRecording) {
        if (cdt.phase == PlaybackPhase::Data && data_bit_is_high(cdt.bit_mask)) {
            ear_bit = EarBitLevelHigh;
        } else if (cdt.phase == PlaybackPhase::RecordingPauseEdge) {
            ear_bit = EarBitLevelHigh;
        }
    }
    cdt.pending_t_states = 0;
    deck_state_changed = 1;
}

void Tape::stop_tape() {
    tape_playing = 0;
    ear_bit = EarBitLevelLow;
    deck_state_changed = 1;
}

void Tape::set_add_tape_pause(bool state) {
    add_pause = state;
}

bool Tape::get_add_tape_pause() const {
    return add_pause;
}

std::int64_t Tape::next_call_sequence_block() {
    const auto& block = blocks[call_sequence.block_index];
    const byte* body = image.get() + block.offset + 1;
    const size_t body_size = block.length - 1;
    const int target_count = static_cast<int>(read_cdt_length(body, body_size, 0, 2));
    if (call_sequence.next_target == target_count) {
        const int continuation = call_sequence.block_index + 1;
        call_sequence = {};
        return continuation;
    }

    const auto offset = read_cdt_length(body, body_size, 2 + 2 * call_sequence.next_target, 2);
    ++call_sequence.next_target;
    return static_cast<std::int64_t>(call_sequence.block_index) + signed_block_displacement(static_cast<int>(offset));
}

void Tape::select_tape_block(int requested_block) {
    std::int64_t next_block = requested_block;
    for (;;) {
        cdt.phase = PlaybackPhase::BlockStart;
        cdt.interval_t_states = 0;

        if (next_block < 0 || next_block >= tape_block_count()) {
            cdt.block_id = EndOfTape;
            initialize_tape_block(tape_block_count() - 1, 0);
            return;
        }

        const int block_index = static_cast<int>(next_block);
        const auto& block = blocks[block_index];
        cdt.block_offset = block.offset;
        cdt.block_id = block.id;
        const byte* body = image.get() + block.offset + 1;
        switch (block.id) {
            case 0x23: // Jump to block.
                next_block += signed_block_displacement(body[0] + body[1] * 256);
                break;

            case 0x24: // Loop start.
                cdt.loop_repeats_remaining = body[0] + body[1] * 256;
                cdt.loop_start_block = block_index + 1;
                next_block++;
                break;

            case 0x25: // Loop end.
                cdt.loop_repeats_remaining--;
                next_block = cdt.loop_repeats_remaining > 0 ? cdt.loop_start_block : next_block + 1;
                break;

            case 0x26: // Call sequence.
                if (call_sequence.block_index >= 0) {
                    // TZX call sequences cannot nest.
                    next_block = tape_block_count();
                    break;
                }
                call_sequence = {block_index, 0};
                [[fallthrough]];

            case 0x27: // Return from sequence, or dispatch the first call target.
                if (call_sequence.block_index >= 0) {
                    next_block = next_call_sequence_block();
                } else {
                    // Seeking into a subroutine can encounter an unpaired return.
                    ++next_block;
                }
                break;

            default:
                if (initialize_tape_block(block_index, block.length)) {
                    return;
                }
                next_block++;
                break;
        }
    }
}

bool Tape::initialize_tape_block(int block_index, int block_length) {
    switch (cdt.block_id) {
        case 0x10:  // standard ROM loader block
            cdt.pulse_t_states = cycle_adjust[2168];
            if (image[cdt.block_offset + 5] == 0xFF) {
                cdt.pulse_count = cycle_adjust[3220];
            } else {
                cdt.pulse_count = cycle_adjust[8064];
            }
            cdt.sync1_t_states = cycle_adjust[667];
            cdt.sync2_t_states = cycle_adjust[735];
            cdt.zero_bit_pulse_t_states = cycle_adjust[855];
            cdt.one_bit_pulse_t_states = cycle_adjust[1710];
            cdt.pause_t_states = ms_to_cycles[image[cdt.block_offset + 1] + (image[cdt.block_offset + 2] * 256)];
            cdt.data_end_offset = cdt.block_offset + block_length;
            data_len = cdt.data_end_offset;
            cdt.last_byte_used_bits = 8;
            cdt.phase = PlaybackPhase::Pilot;
            cdt.interval_t_states = cdt.pulse_t_states;
            cdt.tone_pulse_index = 0;
            current_block = block_index;
            cdt.data_start_offset = cdt.block_offset + 5;
            cdt.bit_pulses_remaining = PulsesPerDataBit;
            break;

        case 0x11:  // non standard TAP block
            cdt.pulse_t_states = cycle_adjust[image[cdt.block_offset + 1] + (image[cdt.block_offset + 2] * 256)];
            cdt.sync1_t_states = cycle_adjust[image[cdt.block_offset + 3] + (image[cdt.block_offset + 4] * 256)];
            cdt.sync2_t_states = cycle_adjust[image[cdt.block_offset + 5] + (image[cdt.block_offset + 6] * 256)];
            cdt.zero_bit_pulse_t_states = cycle_adjust[image[cdt.block_offset + 7] + (image[cdt.block_offset + 8] * 256)];
            cdt.one_bit_pulse_t_states = cycle_adjust[image[cdt.block_offset + 9] + (image[cdt.block_offset + 10] * 256)];
            cdt.pulse_count = cycle_adjust[image[cdt.block_offset + 11] + (image[cdt.block_offset + 12] * 256)];
            cdt.last_byte_used_bits = image[cdt.block_offset + 13];
            cdt.pause_t_states = ms_to_cycles[image[cdt.block_offset + 14] + (image[cdt.block_offset + 15] * 256)];
            cdt.phase = PlaybackPhase::Pilot;
            cdt.interval_t_states = cdt.pulse_t_states;
            cdt.tone_pulse_index = 0;
            current_block = block_index;
            cdt.data_start_offset = cdt.block_offset + 19;
            cdt.data_end_offset = cdt.block_offset + block_length;
            data_len = cdt.data_end_offset;
            break;

        case 0x12:  // pure tone
            cdt.phase = PlaybackPhase::Pilot;
            cdt.pulse_t_states = cycle_adjust[image[cdt.block_offset + 1] + (image[cdt.block_offset + 2] * 256)];
            cdt.pulse_count = image[cdt.block_offset + 3] + (image[cdt.block_offset + 4] * 256);
            cdt.interval_t_states = cdt.pulse_t_states;
            cdt.tone_pulse_index = 1;
            current_block = block_index;
            break;

        case 0x13:  // row of pulses
            cdt.phase = PlaybackPhase::Pilot;
            cdt.pulse_t_states = cycle_adjust[image[cdt.block_offset + 2] + (image[cdt.block_offset + 3] * 256)];
            cdt.pulse_count = image[cdt.block_offset + 1];
            cdt.sequence_pulses_scheduled = 1;
            cdt.next_pulse_offset = cdt.block_offset + 4;
            cdt.interval_t_states = cdt.pulse_t_states;
            current_block = block_index;
            break;

        case 0x14:  // pure data block
            cdt.zero_bit_pulse_t_states = cycle_adjust[image[cdt.block_offset + 1] + (image[cdt.block_offset + 2] * 256)];
            cdt.one_bit_pulse_t_states = cycle_adjust[image[cdt.block_offset + 3] + (image[cdt.block_offset + 4] * 256)];
            cdt.last_byte_used_bits = image[cdt.block_offset + 5];
            cdt.pause_t_states = ms_to_cycles[image[cdt.block_offset + 6] + (image[cdt.block_offset + 7] * 256)];
            cdt.data_end_offset = cdt.block_offset + block_length;
            data_len = cdt.data_end_offset;
            cdt.phase = PlaybackPhase::Data;
            cdt.data_byte_offset = cdt.block_offset + 11;
            cdt.interval_t_states = data_pulse_t_states(FirstDataBitMask);
            cdt.bit_pulses_remaining = PulsesPerDataBit;
            cdt.last_bit_mask = last_mask_for_data_byte();
            cdt.bit_mask = FirstDataBitMask;
            current_block = block_index;
            break;

        case DirectRecording:  // Each sample is an absolute EAR level.
            cdt.sample_t_states = cycle_adjust[image[cdt.block_offset + 1] + (image[cdt.block_offset + 2] * 256)];
            cdt.pause_t_states = ms_to_cycles[image[cdt.block_offset + 3] + (image[cdt.block_offset + 4] * 256)];
            cdt.last_byte_used_bits = image[cdt.block_offset + 5];
            cdt.data_byte_offset = cdt.block_offset + 1 + DirectRecordingHeaderSize;
            cdt.data_end_offset = cdt.block_offset + block_length;
            data_len = cdt.data_end_offset - cdt.data_byte_offset;
            cdt.phase = PlaybackPhase::Data;
            cdt.interval_t_states = cdt.sample_t_states;
            cdt.last_bit_mask = last_mask_for_data_byte();

            cdt.bit_mask = FirstDataBitMask;
            ear_bit = data_bit_is_high(cdt.bit_mask) ? EarBitLevelHigh : EarBitLevelLow;
            current_block = block_index;
            break;

        case 0x20:  // PAUSE or STOP tape
            current_block = block_index;
            cdt.pause_t_states = ms_to_cycles[image[cdt.block_offset + 1] + (image[cdt.block_offset + 2] * 256)];
            if (!cdt.pause_t_states) {
                stop_tape();
            } else {
                cdt.interval_t_states = cdt.pause_t_states;
                cdt.phase = PlaybackPhase::Pause;
            }
            break;

        case 0x2A:  // stop tape in 48k mode
            current_block = block_index;
            break;

        case EndOfTape:
            call_sequence = {};
            cdt.interval_t_states = 30;
            current_block = block_index;
            stop_tape();
            break;

        default:
            return false;
    }
    return true;
}
