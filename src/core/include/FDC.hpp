#ifndef _FDC_HPP_
#define _FDC_HPP_

#include "Types.hpp"
#include "Exception.hpp"
#include "Interface.hpp"
#include "SoundController.hpp"
#include "DSK.hpp"
#include "DataReader.hpp"

#include <deque>
#include <optional>
#include <stdint.h>
#include <string>

class FDC {
    friend class CPC;

private:
    FDC(const FDC&);
    FDC& operator=(const FDC&);

public:
    FDC(Interface& interface, SoundController& sound_controller);
    virtual ~FDC();

    enum class DiskStorage : byte { File, Memory };

    struct EjectedDisk {
        std::string name;
        std::vector<byte> bytes;
        bool write_protected;
    };

    struct DriveStatus {
        uint64_t spindle_phase;
        int spindle_speed;
        byte cylinder;
        byte head;
        bool inserted;
        bool write_protected;
        bool modified;
        bool ready;
        bool led_on;
        bool motor_on;
    };

    void insert_disk(int drive, DSK *disk, DiskStorage storage = DiskStorage::File);
    void eject_disk(int drive);
    // Export acknowledges changes to a memory-backed disk after serialization succeeds.
    std::vector<byte> export_disk(int drive);
    // A modified disk is serialized before detaching. Clean or empty drives return nullopt.
    std::optional<EjectedDisk> eject_disk_to_memory(int drive);
    DSK *get_disk(int drive);
    std::optional<DriveStatus> get_drive_status(int drive) const;
    bool is_disk_inserted(int drive) const;
    bool is_fdd_led_on(int drive) const;

protected:
    enum DriveSound {
        DriveSoundNextTrack = 1,
        DriveSoundPreviousTrack,
        DriveSoundSeekForwardVeryShort,
        DriveSoundSeekForwardShort,
        DriveSoundSeekForwardLong,
        DriveSoundSeekBackVeryShort,
        DriveSoundSeekBackShort,
        DriveSoundSeekBackLong
    };

    enum Direction {
        DirectionFDCtoCPU = 0,
        DirectionCPUtoFDC
    };

    enum class Command {
        Specify = 0,
        SenseDriveStatus,
        Recalibrate,
        SenseInterruptStatus,
        Seek,
        ReadTrack,
        ReadData,
        ReadDeletedData,
        WriteData,
        WriteDeletedData,
        ReadId,
        FormatTrack,
        ScanEqual,
        ScanLowOrEqual,
        ScanHighOrEqual,
        Unknown
    };

    enum Phase {
        PhaseCommand = 0,
        PhaseExecute,
        PhaseResult
    };

    void motor_control(int flags);
    void load_disk_drive_motor_sound(const DataReader& data);
    void load_disk_drive_sound(DriveSound sound, const DataReader& data, double duration_seconds);

private:
    static const int MaxDriveSound = DriveSoundSeekBackLong + 1;

    using CommandHandler = void (FDC::*)();
    typedef void (FDC::*DataBufferFunction)(byte drive, byte track, byte side, byte sector);

    struct CommandDefinition {
        byte opcode;
        byte allowed_modifiers;
        byte command_length;
        byte result_length;
        Direction transfer_direction;
        CommandHandler handler;
        Command kind;
    };

    struct DriveState {
        bool led_on;
        DiskStorage storage;
        DSK *disk_image;
        byte current_track;
        byte new_track;
        byte selected_head;
        byte sector_index;
        byte seek_status;
        int seek_t_states_left;
        bool head_loaded;
        uint64_t head_ready_at;
        uint64_t head_unload_at;
    };

    struct DataTransfer {
        int bytes_remaining;
        byte *cursor;
        byte *begin;
        byte *end;
        uint64_t ready_at;
        bool write_mark_pending;
        size_t write_copies;
    };

    struct TrackLayout {
        int id_offset_t_states[29];
    };

    struct Spindle {
        uint64_t sampled_at;
        uint64_t phase;
        int speed;
    };

    struct SeekSoundEvent {
        DriveSound sound;
        uint64_t play_at;
    };

    struct SeekAudio {
        int previous_short_direction = 0;
        uint64_t last_requested_at = 0;
        uint64_t last_play_at = 0;
        std::deque<SeekSoundEvent> pending;
    };

    void update_states(int t_states);
    byte read_fdc_data();
    byte read_fdc_status();
    void write_fdc_data(byte value);
    void reset();
    void reset_without_sound();
    void play_sound(DriveSound sound, int drive);
    void play_seek_sound(DriveSound sound, int drive);
    void update_seek_sounds(int drive);
    void clear_seek_sounds(int drive);
    void stop_sound(DriveSound sound, int drive);
    void play_drive_motor_sound();
    void stop_drive_motor_sound();

    Interface& interface;
    SoundController& sound_controller;

    int step_interval_ms;
    int head_load_t_states;
    int head_unload_t_states;
    bool non_dma;
    int motor_on;
    int activity_led_on;
    word flags;
    Phase phase;
    byte command_bytes_received;
    byte result_bytes_read;
    static std::string fdc_command_name(Command command);

    CommandDefinition active_command;
    byte command_bytes[13];
    byte result_bytes[9];
    DataTransfer transfer;
    byte current_drive;
    uint64_t clock_t_states;
    uint64_t host_ready_at;
    uint64_t pending_result_at;
    Spindle spindle;
    uint64_t sector_id_at;
    byte seek_busy_drive_bits; // Set from seek start until SENSE INTERRUPT STATUS reports completion.
    DriveState drives[2];
    SeekAudio seek_audio[2];

    static const CommandDefinition command_definitions[];

    int sound_identifier[MaxDriveSound][2];
    uint64_t seek_sample_t_states[MaxDriveSound]{};
    float seek_sound_pitch = 1.0f;
    byte format_ids[4096];

    void detach_disk(int drive);
    void receive_command_byte(byte value);
    byte read_result_byte();
    byte read_execution_byte();
    void finish_read_sector();
    void write_execution_byte(byte value);
    void compare_scan_byte(byte value);
    void finish_write_transfer();
    void finish_format_track();
    bool advance_multitrack_head();
    void enter_result();
    void wait_for_result(uint64_t at);
    void abort_transfer(byte st0, byte st1);
    void schedule_transfer(uint64_t at);
    bool drive_ready(int drive) const;
    Spindle spindle_at(uint64_t at) const;
    uint64_t motor_ready_at() const;
    uint64_t load_head();
    uint64_t index_after(uint64_t at) const;
    uint64_t next_sector_id(uint64_t at, int offset_t_states) const;
    static TrackLayout make_track_layout(const DSK& disk, byte cylinder, byte head);
    void prepare_sector_transfer(DSK *disk, byte track, byte head, byte sector_index);
    byte find_sector_by_chrn(uint64_t not_before);
    bool initialize_result_status();
    bool select_data_command_drive();
    bool check_formatted_track();
    void set_read_completion_status();
    void copy_command_chrn_to_result();
    bool stop_on_id_crc(const DSK::dsk_sector_t& id);
    bool stop_on_missing_data_mark();
    void finish_scan_at_index(uint64_t at);
    void prepare_read_sector();
    void start_read_track();
    void start_read_id();
    void start_read_data();
    void prepare_scan_sector();
    void start_scan();
    void start_seek();
    void specify();
    void prepare_write_sector();
    void start_write_data();
    void start_format_track();
    void sense_interrupt_status();
    void sense_drive_status();
    void start_recalibrate();
    void prepare_read_track_sector(uint64_t not_before);
};

#endif
