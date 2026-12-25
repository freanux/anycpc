#ifndef _TAPE_HPP_
#define _TAPE_HPP_

#include "Types.hpp"
#include "Exception.hpp"
#include "DataReader.hpp"

#include <memory>
#include <string>
#include <vector>

class TapeException : public Exception {
public:
    TapeException(const char *msg) : Exception(msg) { }
    TapeException(const std::string& msg) : Exception(msg) { }
};

class Tape {
    friend class CPC;
    friend class PSG8912;

private:
    Tape(const Tape&);
    Tape& operator=(const Tape&);

public:
    Tape();
    ~Tape();

    void insert_tape(const DataReader& data);
    bool is_tape_inserted() const;
    bool is_play_pressed() const;
    bool is_tape_motor_on() const;
    bool is_tape_ear_high() const;
    int tape_block_count() const;
    byte tape_block_id(int block_index) const;
    int tape_current_block() const;
    int tape_debugger_block_length() const;
    void seek_tape_block(int block_index);
    void eject_tape();
    void rewind_tape();
    void start_tape();
    void stop_tape();
    void set_add_tape_pause(bool state);
    bool get_add_tape_pause() const;

protected:
    static const int TapeVolume;
    static const int EarBitLevelLow;
    static const int EarBitLevelHigh;

    void reset();

private:
    static std::string tape_block_description(int block, byte block_id);

    enum class PlaybackPhase { Pilot = 0, Sync1, Sync2, Data, Pause, BlockStart, RecordingPauseEdge };

    struct TapeBlock {
        byte id;
        int offset;
        int length; // Includes the block ID.
    };

    struct CdtState {
        int block_offset;
        int block_id;

        int loop_repeats_remaining;
        int loop_start_block;

        PlaybackPhase phase;
        int pending_t_states;
        int interval_t_states;

        int pulse_count;
        int tone_pulse_index;
        int sequence_pulses_scheduled;
        int next_pulse_offset;
        int pulse_t_states;
        int sync1_t_states;
        int sync2_t_states;

        int zero_bit_pulse_t_states;
        int one_bit_pulse_t_states;
        int sample_t_states;
        int pause_t_states;
        int data_start_offset;
        int data_end_offset;
        int data_byte_offset;
        int bit_pulses_remaining;
        int bit_mask;
        int last_bit_mask;
        int last_byte_used_bits;
        int last_bit_masks[8];
    };

    int current_block;
    int data_len; // End offset for pulse-encoded data, payload length for direct recording.
    int deck_state_changed;
    int *cycle_adjust;
    int *ms_to_cycles;
    bool add_pause;

    byte ear_bit;
    int motor_on;
    int tape_playing;
    byte tape_wr;

    CdtState cdt;
    struct CallSequence {
        int block_index = -1;
        int next_target = 0;
    } call_sequence;
    std::unique_ptr<byte[]> image;
    std::vector<TapeBlock> blocks;

    static std::vector<TapeBlock> index_blocks(const byte* image, size_t image_size);
    void update_states(int t_states);
    void advance_pulse_data_block();
    void advance_direct_recording();
    bool advance_data_bit();
    int last_mask_for_data_byte() const;
    bool data_bit_is_high(int mask) const;
    int data_pulse_t_states(int mask) const;
    void finish_data_block();
    std::int64_t next_call_sequence_block();
    void select_tape_block(int block_index);
    bool initialize_tape_block(int block_index, int block_length);
};

#endif
