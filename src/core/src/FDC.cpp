#include "FDC.hpp"
#include "CpcClock.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <cstring>

std::string FDC::fdc_command_name(Command command)
{
    static const char *const names[] = {
        "Specify", "Sense device status", "Recalibrate",
        "Sense interrupt status", "Seek", "Read diagnostic",
        "Read data", "Read deleted data", "Write data",
        "Write deleted data", "Read ID", "Write ID", "Scan equal",
        "Scan low or equal", "Scan high or equal", "???"
    };
    const auto index = static_cast<unsigned>(command);
    const auto unknown = static_cast<unsigned>(Command::Unknown);
    return names[index < unknown ? index : unknown];
}

// Timing constants are in Z80 T-states unless expressed per millisecond.
static const int MfmByteTStates = CpcClock::NominalCpuHz / 250'000 * 8; // 250 kbit/s at a nominal 4 MHz Z80 clock.
static const int MfmWriteServiceWindow = 104; // 13 us at the reference 8 MHz FDC clock, scaled to 4 MHz.
static const int HostByteDelay = 32; // Approximate command/result RQM turnaround.
static const int RevolutionTStates = CpcClock::NominalCpuHz / 5; // 300 rpm at a nominal 4 MHz.
// Assume symmetric 400 ms ramps until measured spindle timings are available.
// Speed is in units of 1/NominalSpindleSpeed and changes by one unit per T-state.
static const int NominalSpindleSpeed = 2 * RevolutionTStates;
// Integrate twice the speed to keep the area under each linear ramp exact.
static const uint64_t PhasePerTState = 2ULL * NominalSpindleSpeed;
static const uint64_t PhasePerRevolution = PhasePerTState * RevolutionTStates;
static const int IndexPreambleBytes = 80 + 16 + 50; // Gap 4A, sync/IAM, gap 1
static const int SectorIdBytes = 16 + 4 + 2; // Sync/IDAM, CHRN, CRC
static const int IdToPayloadBytes = 22 + 16 + 1; // Gap 2, sync/DAM, first payload byte
static const int SectorOverheadBytes = SectorIdBytes + IdToPayloadBytes - 1 + 2; // Includes data CRC
static const int SeekTStatesPerMillisecond = CpcClock::NominalCpuHz / 1000;
static const int ShortSeekSoundPause = 15 * SeekTStatesPerMillisecond;
static const int BaseSeekDelay = 0; //400000;

static const int CmdCode = 0;
static const int CmdUnit = 1;
static const int CmdC = 2;
static const int CmdH = 3;
static const int CmdR = 4;
static const int CmdN = 5;
static const int CmdEOT = 6;
static const int CmdGPL = 7;
static const int CmdDTL = 8;
static const int ScanStepIndex = 8;
static const int SpecifySrtHut = 1;
static const int SpecifyHltNd = 2;
static const int SeekCylinder = 2;
static const int FormatSizeCode = 2;
static const int FormatSectorCount = 3;
static const int FormatGap = 4;
static const int FormatFiller = 5;

static const int ResST0 = 0;
static const int ResST1 = 1;
static const int ResST2 = 2;
static const int ResC = 3;
static const int ResH = 4;
static const int ResR = 5;
static const int ResN = 6;

// SENSE DRIVE STATUS and SENSE INTERRUPT STATUS have their own result layouts.
static const int ResST3 = 0;
static const int ResPresentCylinder = 1;

static const byte HeadAndUnitMask = 0x07;
static const byte UnitSelectMask = 0x03;

static const byte St0NotReady = 0x08;
static const byte St0SeekEnd = 0x20;
static const byte St0InterruptCodeMask = 0xc0;
static const byte St0AbnormalTermination = 0x40;
static const byte St0InvalidCommand = 0x80;
static const byte St0ReadyChanged = 0xc0;
static const byte St0AbnormalNotReady = St0AbnormalTermination | St0NotReady;

static const byte St1MissingAddressMark = 0x01;
static const byte St1NotWritable = 0x02;
static const byte St1NoData = 0x04;
static const byte St1Overrun = 0x10;
static const byte St1DataError = 0x20;
static const byte St1EndOfCylinder = 0x80;
static const byte St2MissingDataMark = 0x01;
static const byte St2BadCylinder = 0x02;
static const byte St2ScanNotSatisfied = 0x04;
static const byte St2ScanEqualHit = 0x08;
static const byte St2WrongCylinder = 0x10;
static const byte St2DataErrorInDataField = 0x20;
static const byte St2ControlMark = 0x40;
static const byte St2DefinedBits = 0x7f;

static const byte St3TwoSide = 0x08;
static const byte St3TrackZero = 0x10;
static const byte St3Ready = 0x20;
static const byte St3WriteProtected = 0x40;

static const byte SectorReadST1Mask = St1MissingAddressMark | St1NoData | St1DataError;
static const byte SectorReadST2Mask = St2MissingDataMark | St2DataErrorInDataField | St2ControlMark;
static const byte ReadStopsOnST1Mask = St1MissingAddressMark | St1Overrun | St1DataError;
// Preserve the status bits carried over from the image by READ TRACK.
static const byte ReadTrackST2Mask = St2MissingDataMark | St2ScanNotSatisfied | St2DataErrorInDataField;

static const int FlagSkip  = 1;
static const int FlagRandomDataError = 8;
static const int FlagScan = 32;
static const int FlagScanFailed = 64;
static const int FlagStatusDriveA = 128;
static const int FlagStatusDriveB = 256;

static const byte MsrControllerBusy = 0x10;
static const byte MsrNonDmaExecution = 0x20;
static const byte MsrFdcToCpu = 0x40;
static const byte MsrRequestForMaster = 0x80;

static constexpr byte SkipMismatchedMark = 0x20;
static constexpr byte MultiTrack = 0x80;

constexpr FDC::CommandDefinition FDC::command_definitions[] = {
    // Controller and drive commands.
    { 0x03, 0x00, 3, 0, DirectionFDCtoCPU, &FDC::specify, Command::Specify },
    { 0x08, 0x00, 1, 2, DirectionFDCtoCPU, &FDC::sense_interrupt_status, Command::SenseInterruptStatus },
    { 0x04, 0x00, 2, 1, DirectionFDCtoCPU, &FDC::sense_drive_status, Command::SenseDriveStatus },
    { 0x07, 0x00, 2, 0, DirectionFDCtoCPU, &FDC::start_recalibrate, Command::Recalibrate },
    { 0x0f, 0x00, 3, 0, DirectionFDCtoCPU, &FDC::start_seek, Command::Seek },

    // Read commands.
    { 0x4a, 0x00, 2, 7, DirectionFDCtoCPU, &FDC::start_read_id, Command::ReadId },
    { 0x42, SkipMismatchedMark, 9, 7, DirectionFDCtoCPU, &FDC::start_read_track, Command::ReadTrack },
    { 0x46, MultiTrack | SkipMismatchedMark, 9, 7, DirectionFDCtoCPU, &FDC::start_read_data, Command::ReadData },
    { 0x4c, MultiTrack | SkipMismatchedMark, 9, 7, DirectionFDCtoCPU, &FDC::start_read_data, Command::ReadDeletedData },

    // Write and format commands.
    { 0x45, MultiTrack, 9, 7, DirectionCPUtoFDC, &FDC::start_write_data, Command::WriteData },
    { 0x49, MultiTrack, 9, 7, DirectionCPUtoFDC, &FDC::start_write_data, Command::WriteDeletedData },
    { 0x4d, 0x00, 6, 7, DirectionCPUtoFDC, &FDC::start_format_track, Command::FormatTrack },

    // Scan commands.
    { 0x51, MultiTrack | SkipMismatchedMark, 9, 7, DirectionCPUtoFDC, &FDC::start_scan, Command::ScanEqual },
    { 0x59, MultiTrack | SkipMismatchedMark, 9, 7, DirectionCPUtoFDC, &FDC::start_scan, Command::ScanLowOrEqual },
    { 0x5d, MultiTrack | SkipMismatchedMark, 9, 7, DirectionCPUtoFDC, &FDC::start_scan, Command::ScanHighOrEqual },
};

FDC::FDC(Interface& interface, SoundController& sound_controller)
    : interface(interface), sound_controller(sound_controller)
{
    // Clear drive states.
    for (int i = 0; i < 2; i++) {
        memset(&drives[i], 0, sizeof(DriveState));
    }

    // setup current command
    memset(&active_command, 0, sizeof(CommandDefinition));
    active_command.kind = Command::Unknown;

    // clear sounds
    for (int drive = 0; drive < 2; drive++) {
        for (int s = 0; s < MaxDriveSound; s++) {
            sound_identifier[s][drive] = 0;
        }
    }

    // reset fdc
    reset_without_sound();
}

FDC::~FDC() {
    for (int drive = 0; drive < 2; ++drive) {
        DSK *disk = drives[drive].disk_image;
        if (!disk) {
            continue;
        }

        // Destructors must not let save errors escape. Explicit ejects
        // propagate save errors to the caller instead.
        if (drives[drive].storage == DiskStorage::File) {
            try {
                disk->save();
            } catch (...) {
            }
        }

        delete disk;
        drives[drive].disk_image = nullptr;
    }
}

void FDC::load_disk_drive_motor_sound(const DataReader& data) {
    if (!sound_identifier[0][0]) {
        sound_identifier[0][0] = interface.load_sound(data, true);
    }
}

void FDC::load_disk_drive_sound(DriveSound sound, const DataReader& data, double duration_seconds) {
    seek_sample_t_states[sound] = static_cast<uint64_t>(std::ceil(duration_seconds * 1000 * SeekTStatesPerMillisecond));
    for (int drive = 0; drive < 2; drive++) {
        if (!sound_identifier[sound][drive]) {
            sound_identifier[sound][drive] = interface.load_sound(data, false);
            data.reset();
        }
    }
}

void FDC::insert_disk(int drive, DSK *disk, DiskStorage storage) {
    if (drive >= 0 && drive < 2) {
        clear_seek_sounds(drive);
        drives[drive].disk_image = disk;
        drives[drive].storage = storage;
        drives[drive].head_loaded = false;
        if (drive_ready(drive)) {
            flags |= drive == 0 ? FlagStatusDriveA : FlagStatusDriveB;
        }
    }
}

void FDC::eject_disk(int drive) {
    DSK *disk = get_disk(drive);
    if (!disk) {
        return;
    }

    // Save before detaching the image. If saving fails, leave the disc
    // inserted so the caller can report the error without losing changes.
    if (drives[drive].storage == DiskStorage::File) {
        disk->save();
    } else if (disk->is_modified()) {
        throw DSKException("Export the modified disk before ejecting it.");
    }
    detach_disk(drive);
}

std::vector<byte> FDC::export_disk(int drive) {
    DSK *disk = get_disk(drive);
    if (!disk) {
        return {};
    }
    auto bytes = disk->serialize();
    if (drives[drive].storage == DiskStorage::Memory) {
        disk->modified = false;
    }
    return bytes;
}

std::optional<FDC::EjectedDisk> FDC::eject_disk_to_memory(int drive) {
    const DSK *disk = get_disk(drive);
    if (!disk) {
        return std::nullopt;
    }
    std::optional<EjectedDisk> image;
    if (disk->is_modified()) {
        image = EjectedDisk{disk->filename, disk->serialize(), disk->is_write_protected()};
    }
    detach_disk(drive);
    return image;
}

void FDC::detach_disk(int drive) {
    const bool was_ready = drive_ready(drive);
    if (drive == current_drive && phase == PhaseExecute) {
        abort_transfer(St0AbnormalNotReady, 0);
    }
    delete drives[drive].disk_image;
    drives[drive].disk_image = nullptr;
    drives[drive].head_loaded = false;
    clear_seek_sounds(drive);
    if (was_ready) {
        flags |= drive == 0 ? FlagStatusDriveA : FlagStatusDriveB;
    }
}

DSK *FDC::get_disk(int drive) {
    if (drive >= 0 && drive < 2) {
        return drives[drive].disk_image;
    }
    return 0;
}

std::optional<FDC::DriveStatus> FDC::get_drive_status(int drive) const {
    if (drive < 0 || drive >= 2) {
        return std::nullopt;
    }
    const auto& state = drives[drive];
    const DSK *disk = state.disk_image;
    const auto position = spindle_at(clock_t_states);
    return DriveStatus{position.phase, position.speed, state.current_track, state.selected_head,
                       disk != nullptr, disk && disk->is_write_protected(), disk && disk->is_modified(),
                       drive_ready(drive), state.led_on, motor_on != 0};
}

bool FDC::is_disk_inserted(int drive) const {
    if (drive >= 0 && drive < 2) {
        return drives[drive].disk_image != 0;
    }
    return false;
}

bool FDC::is_fdd_led_on(int drive) const {
    if (drive >= 0 && drive < 2) {
        return drives[drive].led_on;
    }
    return false;
}

void FDC::reset() {
    reset_without_sound();
    FDC::stop_drive_motor_sound();
}

void FDC::reset_without_sound() {
    motor_on = 0;
    phase = PhaseCommand;
    command_bytes_received = 0;
    result_bytes_read = 0;
    clock_t_states = 0;
    host_ready_at = 0;
    pending_result_at = 0;
    spindle = {};
    sector_id_at = 0;
    seek_busy_drive_bits = 0;
    step_interval_ms = 0;
    head_load_t_states = 0;
    head_unload_t_states = 0;
    non_dma = true;
    drives[0].head_loaded = false;
    drives[1].head_loaded = false;
    drives[0].seek_t_states_left = 0;
    drives[1].seek_t_states_left = 0;
    activity_led_on = 0;
    flags = 0;
    transfer = {};
    current_drive = 0;

    clear_seek_sounds(0);
    clear_seek_sounds(1);
    drives[0].led_on = false;
    drives[1].led_on = false;
}

bool FDC::drive_ready(int drive) const {
    return motor_on && drives[drive].disk_image && clock_t_states >= motor_ready_at();
}

uint64_t FDC::motor_ready_at() const {
    return spindle.sampled_at + NominalSpindleSpeed - spindle.speed;
}

FDC::Spindle FDC::spindle_at(uint64_t at) const {
    const uint64_t elapsed = at - spindle.sampled_at;
    const int target_speed = motor_on ? NominalSpindleSpeed : 0;
    const int ramp = static_cast<int>(std::min<uint64_t>(elapsed, std::abs(target_speed - spindle.speed)));
    const int speed = spindle.speed + (motor_on ? ramp : -ramp);
    const uint64_t ramp_phase = static_cast<uint64_t>(ramp) * (spindle.speed + speed);
    const uint64_t steady_phase = motor_on ? ((elapsed - ramp) % RevolutionTStates) * PhasePerTState : 0;
    return {at, (spindle.phase + ramp_phase + steady_phase) % PhasePerRevolution, speed};
}

void FDC::motor_control(int flag) {
    if (flag == motor_on) {
        return;
    }
    // The CPC uses one motor latch for both drives. They share the same
    // spindle timing in this model, including during an off/on transition.
    spindle = spindle_at(clock_t_states);
    if (flag) {
        play_drive_motor_sound();
        if (spindle.speed == NominalSpindleSpeed) {
            if (drives[0].disk_image) {
                flags |= FlagStatusDriveA;
            }
            if (drives[1].disk_image) {
                flags |= FlagStatusDriveB;
            }
        }
    } else {
        if (drive_ready(0)) {
            flags |= FlagStatusDriveA;
        }
        if (drive_ready(1)) {
            flags |= FlagStatusDriveB;
        }
        stop_drive_motor_sound();
        if (phase == PhaseExecute) {
            abort_transfer(St0AbnormalNotReady, 0);
        }
        drives[0].head_loaded = false;
        drives[1].head_loaded = false;
        clear_seek_sounds(0);
        clear_seek_sounds(1);
    }
    motor_on = flag;
}

void FDC::play_sound(DriveSound sound, int drive) {
    if (sound_controller.play_drive_noises) {
        interface.play_sound(sound_identifier[sound][drive]);
    }
}

void FDC::play_seek_sound(DriveSound sound, int drive) {
    if (!sound_controller.play_drive_noises) {
        clear_seek_sounds(drive);
        return;
    }

    SeekAudio& audio = seek_audio[drive];
    int short_direction = 0;
    if (sound == DriveSoundNextTrack) {
        short_direction = 1;
    } else if (sound == DriveSoundPreviousTrack) {
        short_direction = -1;
    }

    uint64_t play_at = clock_t_states;
    if (!audio.pending.empty()) {
        // Keep subsequent seeks in order without accumulating pauses during rapid seeks.
        play_at = audio.last_play_at + (clock_t_states - audio.last_requested_at);
    } else if (short_direction && short_direction == -audio.previous_short_direction) {
        const DriveSound previous = short_direction < 0 ? DriveSoundNextTrack : DriveSoundPreviousTrack;
        const auto duration = static_cast<uint64_t>(std::ceil(seek_sample_t_states[previous] /
                                                               static_cast<double>(seek_sound_pitch)));
        play_at = std::max(play_at, audio.last_play_at + duration + ShortSeekSoundPause);
    }

    audio.previous_short_direction = short_direction;
    audio.last_requested_at = clock_t_states;
    audio.last_play_at = play_at;
    if (play_at == clock_t_states) {
        play_sound(sound, drive);
    } else {
        audio.pending.push_back({sound, play_at});
    }
}

void FDC::update_seek_sounds(int drive) {
    if (!sound_controller.play_drive_noises) {
        clear_seek_sounds(drive);
        return;
    }

    auto& pending = seek_audio[drive].pending;
    while (!pending.empty() && pending.front().play_at <= clock_t_states) {
        play_sound(pending.front().sound, drive);
        pending.pop_front();
    }
}

void FDC::clear_seek_sounds(int drive) {
    seek_audio[drive].previous_short_direction = 0;
    seek_audio[drive].pending.clear();
}

void FDC::stop_sound(DriveSound sound, int drive) {
    interface.stop_sound(sound_identifier[sound][drive]);
}

void FDC::play_drive_motor_sound() {
    if (sound_controller.play_drive_noises) {
        interface.play_sound(sound_identifier[0][0]);
    }
}

void FDC::stop_drive_motor_sound() {
    interface.stop_sound(sound_identifier[0][0]);
}

byte FDC::find_sector_by_chrn(uint64_t not_before) {
    DriveState& drive = drives[current_drive];
    const auto& track = drive.disk_image->tracks[drive.current_track][drive.selected_head];
    const auto layout = make_track_layout(*drive.disk_image, drive.current_track, drive.selected_head);
    const uint64_t second_index = index_after(index_after(not_before));
    sector_id_at = second_index;
    byte found = 0xff;
    for (byte index = 0; index < track.number_of_sectors; ++index) {
        const auto& id = track.sectors[index];
        if (id.H != command_bytes[CmdH] || id.R != command_bytes[CmdR] || id.N != command_bytes[CmdN]) {
            continue;
        }
        if (id.C != command_bytes[CmdC]) {
            result_bytes[ResST2] |= id.C == 0xff ? St2BadCylinder : St2WrongCylinder;
            continue;
        }
        const uint64_t at = next_sector_id(not_before, layout.id_offset_t_states[index]);
        if (at < sector_id_at) {
            sector_id_at = at;
            found = index;
        }
    }
    if (found != 0xff) {
        const auto& id = track.sectors[found];
        if ((id.ST1 & St1DataError) || (id.ST2 & St2DataErrorInDataField)) {
            flags |= FlagRandomDataError;
        }
        result_bytes[ResST2] &= ~(St2BadCylinder | St2WrongCylinder);
        drive.sector_index = found;
    } else if (result_bytes[ResST2] & St2BadCylinder) {
        result_bytes[ResST2] &= ~St2WrongCylinder;
    }
    return found;
}

bool FDC::initialize_result_status() {
    memset(result_bytes, 0, sizeof(result_bytes));
    byte status = command_bytes[CmdUnit] & HeadAndUnitMask;
    if (!drive_ready(current_drive)) {
        status |= St0AbnormalNotReady;
    }
    result_bytes[ResST0] = status;
    return (status & St0NotReady) != 0;
}

byte FDC::read_fdc_status() {
    switch (phase) {
        case PhaseExecute: {
            byte status = seek_busy_drive_bits | MsrControllerBusy | (non_dma ? MsrNonDmaExecution : 0);
            if (active_command.transfer_direction == DirectionFDCtoCPU) {
                status |= MsrFdcToCpu;
            }
            if (!pending_result_at && clock_t_states >= transfer.ready_at) {
                status |= MsrRequestForMaster;
            }
            return status;
        }
        case PhaseResult:
            return seek_busy_drive_bits | MsrFdcToCpu | MsrControllerBusy |
                (clock_t_states >= host_ready_at ? MsrRequestForMaster : 0);
        default:
            return seek_busy_drive_bits | (command_bytes_received ? MsrControllerBusy : 0) |
                (clock_t_states >= host_ready_at ? MsrRequestForMaster : 0);
    }
}

void FDC::enter_result() {
    DriveState& drive = drives[current_drive];
    if (active_command.result_length == 7 && drive.head_loaded) {
        drive.head_unload_at = clock_t_states + head_unload_t_states;
    }
    pending_result_at = 0;
    transfer = {};
    host_ready_at = clock_t_states + HostByteDelay;
    phase = PhaseResult;
}

void FDC::wait_for_result(uint64_t at) {
    transfer = {};
    pending_result_at = at;
    phase = PhaseExecute;
}

void FDC::abort_transfer(byte st0, byte st1) {
    if (st0 & St0NotReady) {
        result_bytes[ResST0] &= HeadAndUnitMask;
        result_bytes[ResST1] = 0;
        result_bytes[ResST2] = 0;
    }
    result_bytes[ResST0] |= st0;
    result_bytes[ResST1] |= st1;
    if (active_command.kind != Command::ReadId && active_command.kind != Command::FormatTrack) {
        copy_command_chrn_to_result();
    }
    enter_result();
}

void FDC::schedule_transfer(uint64_t at) {
    pending_result_at = 0;
    transfer.ready_at = at;
}

uint64_t FDC::load_head() {
    DriveState& drive = drives[current_drive];
    if (!drive.head_loaded || (drive.head_unload_at && clock_t_states >= drive.head_unload_at)) {
        drive.head_loaded = true;
        drive.head_ready_at = clock_t_states + head_load_t_states;
    }
    drive.head_unload_at = 0;
    return drive.head_ready_at > clock_t_states ? drive.head_ready_at : clock_t_states;
}

uint64_t FDC::index_after(uint64_t at) const {
    return next_sector_id(at + 1, 0);
}

uint64_t FDC::next_sector_id(uint64_t at, int offset_t_states) const {
    // Sector searches start once the spindle is ready and run at nominal speed.
    // Truncating the phase reports a crossing on the first T-state at or after it.
    const uint64_t phase_t_states = spindle_at(at).phase / PhasePerTState;
    return at + (offset_t_states + RevolutionTStates - phase_t_states) % RevolutionTStates;
}

FDC::TrackLayout FDC::make_track_layout(const DSK& disk, byte cylinder, byte head) {
    const auto& track = disk.tracks[cylinder][head];
    TrackLayout layout{};
    const int count = track.number_of_sectors;
    if (!count) {
        return layout;
    }

    int payload_sizes[29];
    int used_bytes = IndexPreambleBytes + count * SectorOverheadBytes;
    for (int index = 0; index < count; ++index) {
        const byte size_code = track.sectors[index].N;
        const int nominal = size_code <= 7 ? 128 << size_code : 128;
        const int stored = static_cast<int>(disk.stored_sector_size(track, index));
        // Short or missing stored data still occupies a sector slot. Multiple
        // complete copies in an EDSK can represent a single weak sector.
        const bool extended_length = disk.image_type == DSK::ImageTypeExtended &&
            stored > nominal && stored % nominal != 0;
        payload_sizes[index] = extended_length ? stored : nominal;
        used_bytes += payload_sizes[index];
    }

    const int bytes_per_revolution = RevolutionTStates / MfmByteTStates;
    if (used_bytes > bytes_per_revolution) {
        // DSK can describe overlapping sectors without recording their positions.
        for (int index = 0; index < count; ++index) {
            layout.id_offset_t_states[index] = index * RevolutionTStates / count;
        }
        return layout;
    }

    const int gap3 = std::min<int>(track.gap3, (bytes_per_revolution - used_bytes) / count);
    int offset = IndexPreambleBytes + SectorIdBytes;
    for (int index = 0; index < count; ++index) {
        layout.id_offset_t_states[index] = offset * MfmByteTStates;
        offset += payload_sizes[index] + SectorOverheadBytes + gap3;
    }
    return layout;
}

void FDC::set_read_completion_status() {
    result_bytes[ResST0] |= St0AbnormalTermination;
    result_bytes[ResST1] |= St1EndOfCylinder;

    if (active_command.kind != Command::ReadTrack) {
        if ((result_bytes[ResST1] & ~St1EndOfCylinder) || (result_bytes[ResST2] & St2DefinedBits)) {
            result_bytes[ResST1] &= ~St1EndOfCylinder;
            if ((result_bytes[ResST1] & St1DataError) || (result_bytes[ResST2] & St2DataErrorInDataField)) {
                result_bytes[ResST2] &= ~St2ControlMark;
            } else if (result_bytes[ResST2] & St2ControlMark) {
                result_bytes[ResST0] &= ~St0InterruptCodeMask;
                result_bytes[ResST1] &= ~St1EndOfCylinder;
            }
        }
    }
}

void FDC::copy_command_chrn_to_result() {
    result_bytes[ResC] = command_bytes[CmdC];
    result_bytes[ResH] = command_bytes[CmdH];
    result_bytes[ResR] = command_bytes[CmdR];
    result_bytes[ResN] = command_bytes[CmdN];
}

bool FDC::stop_on_id_crc(const DSK::dsk_sector_t& id) {
    if (!(id.ST1 & St1DataError) || (id.ST2 & St2DataErrorInDataField)) {
        return false;
    }
    result_bytes[ResST0] |= St0AbnormalTermination;
    result_bytes[ResST1] = St1DataError;
    if (active_command.kind == Command::WriteData || active_command.kind == Command::WriteDeletedData) {
        result_bytes[ResST1] |= St1NoData;
    }
    copy_command_chrn_to_result();
    wait_for_result(sector_id_at);
    return true;
}

bool FDC::stop_on_missing_data_mark() {
    if (!(result_bytes[ResST2] & St2MissingDataMark)) {
        return false;
    }
    result_bytes[ResST0] |= St0AbnormalTermination;
    result_bytes[ResST1] |= St1MissingAddressMark;
    copy_command_chrn_to_result();
    wait_for_result(sector_id_at + IdToPayloadBytes * MfmByteTStates);
    return true;
}

void FDC::prepare_sector_transfer(DSK *disk, byte track, byte head, byte sector_index) {
    const byte size_code = command_bytes[CmdN];
    const bool writing = active_command.kind == Command::WriteData || active_command.kind == Command::WriteDeletedData;
    if (size_code > 7 || !disk ||
        !disk->set_data_buffer(track, head, sector_index, writing, &transfer.begin, &transfer.end, transfer.write_copies)) {
        result_bytes[ResST0] |= St0AbnormalTermination;
        result_bytes[ResST1] |= St1NoData;
        copy_command_chrn_to_result();
        wait_for_result(sector_id_at + MfmByteTStates);
        return;
    }
    if (size_code == 0) {
        const byte data_length = flags & FlagScan ? 128 : command_bytes[CmdDTL];
        transfer.bytes_remaining = data_length == 0 || data_length > 0x80 ? 0x80 : data_length;
    } else {
        transfer.bytes_remaining = 128 << size_code;
    }
    transfer.cursor = transfer.begin;
    transfer.write_mark_pending = writing;
    if (flags & FlagScan) {
        result_bytes[ResST2] |= St2ScanEqualHit;
    }
    schedule_transfer(sector_id_at + IdToPayloadBytes * MfmByteTStates);
}

void FDC::prepare_read_sector() {
    const DriveState& drive = drives[current_drive];
    DSK *disk = drive.disk_image;
    uint64_t search_at = load_head();
    for (;;) {
        const byte sector = find_sector_by_chrn(search_at);
        if (sector == 0xff) {
            result_bytes[ResST0] |= St0AbnormalTermination;
            result_bytes[ResST1] |= St1NoData;
            copy_command_chrn_to_result();
            wait_for_result(sector_id_at);
            return;
        }

        const auto& id = disk->tracks[drive.current_track][drive.selected_head].sectors[sector];
        if (stop_on_id_crc(id)) {
            return;
        }
        result_bytes[ResST1] = id.ST1 & SectorReadST1Mask;
        result_bytes[ResST2] = id.ST2 & SectorReadST2Mask;
        if (stop_on_missing_data_mark()) {
            return;
        }
        if (active_command.kind == Command::ReadDeletedData) {
            result_bytes[ResST2] ^= St2ControlMark;
        }
        if (!(result_bytes[ResST2] & St2ControlMark)) {
            prepare_sector_transfer(disk, drive.current_track, drive.selected_head, sector);
            return;
        }
        if (!(flags & FlagSkip)) {
            command_bytes[CmdEOT] = command_bytes[CmdR];
            prepare_sector_transfer(disk, drive.current_track, drive.selected_head, sector);
            return;
        }
        // SK skips the data field and its CRC when the address mark differs.
        result_bytes[ResST1] &= ~St1DataError;
        result_bytes[ResST2] &= ~St2DataErrorInDataField;
        if (command_bytes[CmdR] == command_bytes[CmdEOT]) {
            set_read_completion_status();
            copy_command_chrn_to_result();
            wait_for_result(sector_id_at + MfmByteTStates);
            return;
        }
        ++command_bytes[CmdR];
        search_at = sector_id_at + 1;
    }
}

bool FDC::select_data_command_drive() {
    current_drive = command_bytes[CmdUnit] & 1;
    DriveState& drive = drives[current_drive];
    activity_led_on = 1;
    drive.led_on = true;
    if (initialize_result_status()) {
        copy_command_chrn_to_result();
        enter_result();
        return false;
    }

    drive.selected_head = (command_bytes[CmdUnit] >> 2) & 1;
    return true;
}

bool FDC::check_formatted_track() {
    const DriveState& drive = drives[current_drive];
    if (drive.disk_image->tracks[drive.current_track][drive.selected_head].number_of_sectors) {
        return true;
    }

    result_bytes[ResST0] |= St0AbnormalTermination;
    result_bytes[ResST1] |= St1MissingAddressMark;
    copy_command_chrn_to_result();
    wait_for_result(index_after(index_after(load_head())));
    return false;
}

void FDC::start_read_track() {
    if (select_data_command_drive() && check_formatted_track()) {
        command_bytes[CmdR] = 1;
        drives[current_drive].sector_index = 0;
        prepare_read_track_sector(index_after(load_head()));
    }
}

void FDC::start_read_id() {
    current_drive = command_bytes[CmdUnit] & 1;
    DriveState& drive = drives[current_drive];
    activity_led_on = 1;
    drive.led_on = true;
    if (initialize_result_status()) {
        enter_result();
        return;
    }

    drive.selected_head = (command_bytes[CmdUnit] >> 2) & 1;
    const auto& track = drive.disk_image->tracks[drive.current_track][drive.selected_head];
    const uint64_t search_at = load_head();
    if (!track.number_of_sectors) {
        result_bytes[ResST0] |= St0AbnormalTermination;
        result_bytes[ResST1] |= St1MissingAddressMark;
        wait_for_result(index_after(index_after(search_at)));
        return;
    }

    const auto layout = make_track_layout(*drive.disk_image, drive.current_track, drive.selected_head);
    uint64_t id_at = index_after(search_at) + RevolutionTStates;
    byte sector = 0;
    for (byte index = 0; index < track.number_of_sectors; ++index) {
        const uint64_t at = next_sector_id(search_at, layout.id_offset_t_states[index]);
        if (at < id_at) {
            id_at = at;
            sector = index;
        }
    }

    const auto& id = track.sectors[sector];
    result_bytes[ResC] = id.C;
    result_bytes[ResH] = id.H;
    result_bytes[ResR] = id.R;
    result_bytes[ResN] = id.N;
    if ((id.ST1 & St1DataError) && !(id.ST2 & St2DataErrorInDataField)) {
        result_bytes[ResST0] |= St0AbnormalTermination;
        result_bytes[ResST1] |= St1DataError;
    }
    drive.sector_index = sector;
    wait_for_result(id_at);
}

void FDC::start_read_data() {
    if (select_data_command_drive() && check_formatted_track()) {
        prepare_read_sector();
    }
}

void FDC::prepare_scan_sector() {
    const DriveState& drive = drives[current_drive];
    DSK *disk = drive.disk_image;
    flags &= ~FlagScanFailed;
    uint64_t search_at = load_head();
    for (;;) {
        const byte sector = find_sector_by_chrn(search_at);
        if (sector == 0xff) {
            result_bytes[ResST0] |= St0AbnormalTermination;
            result_bytes[ResST1] |= St1NoData;
            copy_command_chrn_to_result();
            wait_for_result(sector_id_at);
            return;
        }
        const auto& id = disk->tracks[drive.current_track][drive.selected_head].sectors[sector];
        if (stop_on_id_crc(id)) {
            return;
        }
        result_bytes[ResST1] = id.ST1 & SectorReadST1Mask;
        result_bytes[ResST2] = (result_bytes[ResST2] & St2ControlMark) | (id.ST2 & SectorReadST2Mask);
        if (stop_on_missing_data_mark()) {
            return;
        }
        if (!(flags & FlagSkip) || !(id.ST2 & St2ControlMark)) {
            prepare_sector_transfer(disk, drive.current_track, drive.selected_head, sector);
            return;
        }
        const int next_sector = command_bytes[CmdR] + command_bytes[ScanStepIndex];
        if (command_bytes[CmdR] < command_bytes[CmdEOT] && next_sector > command_bytes[CmdEOT]) {
            finish_scan_at_index(sector_id_at);
            return;
        }
        if (next_sector > command_bytes[CmdEOT]) {
            result_bytes[ResST1] = 0;
            result_bytes[ResST2] = St2ControlMark | St2ScanNotSatisfied;
            copy_command_chrn_to_result();
            wait_for_result(sector_id_at + MfmByteTStates);
            return;
        }
        command_bytes[CmdR] = next_sector;
        search_at = sector_id_at + 1;
    }
}

void FDC::start_scan() {
    if (select_data_command_drive() && check_formatted_track()) {
        if (command_bytes[ScanStepIndex] != 2) {
            command_bytes[ScanStepIndex] = 1;
        }
        flags |= FlagScan;
        prepare_scan_sector();
    }
}

void FDC::start_seek() {
    current_drive = command_bytes[CmdUnit] & 0x01;
    const int drive = current_drive;
    DriveState& selected = drives[drive];

    phase = PhaseCommand;
    if (selected.seek_t_states_left) {
        return;
    }

    activity_led_on = 1;
    selected.led_on = true;

    const bool not_ready = initialize_result_status();
    selected.seek_status = (result_bytes[ResST0] & ~UnitSelectMask) | drive;
    seek_busy_drive_bits |= 1 << drive;
    // The head can move onto a cylinder missing from the disk image.
    selected.new_track = not_ready ? selected.current_track :
        static_cast<byte>(std::min<int>(command_bytes[SeekCylinder], DSK::TrackMax - 1));
    if (!not_ready) {
        const int seek_distance = selected.new_track - selected.current_track;
        selected.seek_t_states_left = BaseSeekDelay + std::abs(seek_distance) * SeekTStatesPerMillisecond * step_interval_ms;
        if (seek_distance < 0) {
            if (seek_distance < -18) {
                play_seek_sound(DriveSoundSeekBackLong, drive);
            } else if (seek_distance == -1 || seek_distance == -2) {
                play_seek_sound(DriveSoundPreviousTrack, drive);
            } else if (seek_distance < -9) {
                play_seek_sound(DriveSoundSeekBackShort, drive);
            } else {
                play_seek_sound(DriveSoundSeekBackVeryShort, drive);
            }
        } else {
            if (seek_distance > 18) {
                play_seek_sound(DriveSoundSeekForwardLong, drive);
            } else if (seek_distance == 1 || seek_distance == 2) {
                play_seek_sound(DriveSoundNextTrack, drive);
            } else if (seek_distance > 9) {
                play_seek_sound(DriveSoundSeekForwardShort, drive);
            } else if (seek_distance > 0) {
                play_seek_sound(DriveSoundSeekForwardVeryShort, drive);
            }
        }
    }

    if (!selected.seek_t_states_left) {
        selected.current_track = selected.new_track;
    }
}

void FDC::specify() {
    int i, drive;

    step_interval_ms = ((16 - (command_bytes[SpecifySrtHut] >> 4)) << 1);
    head_unload_t_states = (command_bytes[SpecifySrtHut] & 0x0f) * 32 * SeekTStatesPerMillisecond;
    head_load_t_states = (command_bytes[SpecifyHltNd] >> 1) * 4 * SeekTStatesPerMillisecond;
    non_dma = command_bytes[SpecifyHltNd] & 1;
    seek_sound_pitch = 1.0f + ((12.0f - step_interval_ms) / 40.0f);
    for (drive = 0; drive < 2; drive++) {
        for (i = 1; i < 9; i++) {
            interface.set_sound_pitch(sound_identifier[i][drive], seek_sound_pitch);
        }
    }

    phase = PhaseCommand;
}

void FDC::prepare_write_sector() {
    byte drive, track, side, sector;

    drive = current_drive;
    track = drives[drive].current_track;
    side = drives[drive].selected_head;
    sector = find_sector_by_chrn(load_head());

    if (sector < 0xff) {
        DSK *disk = drives[drive].disk_image;
        if (!stop_on_id_crc(disk->tracks[track][side].sectors[sector])) {
            prepare_sector_transfer(disk, track, side, sector);
        }
    } else {
        result_bytes[ResST0] |= St0AbnormalTermination;
        result_bytes[ResST1] |= St1NoData;
        copy_command_chrn_to_result();
        wait_for_result(sector_id_at);
    }
}

void FDC::start_write_data() {
    if (!select_data_command_drive()) {
        return;
    }

    if (drives[current_drive].disk_image->write_protected) {
        result_bytes[ResST0] |= St0AbnormalTermination;
        result_bytes[ResST1] |= St1NotWritable;
        copy_command_chrn_to_result();
        enter_result();
    } else if (check_formatted_track()) {
        prepare_write_sector();
    }
}

void FDC::start_format_track() {
    current_drive = command_bytes[CmdUnit] & 1;
    DriveState& drive = drives[current_drive];
    activity_led_on = 1;
    drive.led_on = true;
    const bool not_ready = initialize_result_status();
    result_bytes[ResC] = drive.current_track;
    result_bytes[ResH] = (command_bytes[CmdUnit] >> 2) & 1;
    result_bytes[ResN] = command_bytes[FormatSizeCode];
    if (not_ready) {
        enter_result();
        return;
    }

    drive.selected_head = result_bytes[ResH];
    DSK *disk = drive.disk_image;
    if (disk->write_protected) {
        abort_transfer(St0AbnormalTermination, St1NotWritable);
    } else if (!disk->can_format_track(drive.current_track, drive.selected_head,
                                      command_bytes[FormatSizeCode], command_bytes[FormatSectorCount])) {
        abort_transfer(St0AbnormalTermination, St1NoData);
    } else {
        transfer.bytes_remaining = command_bytes[FormatSectorCount] * 4;
        transfer.cursor = format_ids;
        transfer.begin = format_ids;
        transfer.end = format_ids + transfer.bytes_remaining;
        schedule_transfer(index_after(load_head()));
    }
}

void FDC::sense_interrupt_status() {
    for (int drive = 0; drive < 2; ++drive) {
        const byte busy_bit = 1 << drive;
        const DriveState& selected = drives[drive];
        if ((seek_busy_drive_bits & busy_bit) && !selected.seek_t_states_left) {
            seek_busy_drive_bits &= ~busy_bit;
            flags &= ~(drive == 0 ? FlagStatusDriveA : FlagStatusDriveB);
            result_bytes[ResST0] = selected.seek_status | St0SeekEnd;
            result_bytes[ResPresentCylinder] = selected.current_track;
            current_drive = drive;
            enter_result();
            return;
        }
    }
    for (int drive = 0; drive < 2; ++drive) {
        const int status_flag = drive == 0 ? FlagStatusDriveA : FlagStatusDriveB;
        if (flags & status_flag) {
            flags &= ~status_flag;
            result_bytes[ResST0] = St0ReadyChanged | drive | (drive_ready(drive) ? 0 : St0NotReady);
            result_bytes[ResPresentCylinder] = drives[drive].current_track;
            enter_result();
            return;
        }
    }

    result_bytes[ResST0] = St0InvalidCommand;
    active_command.result_length = 1;
    enter_result();
}

void FDC::sense_drive_status() {
    current_drive = command_bytes[CmdUnit] & 0x01;
    byte status = command_bytes[CmdUnit] & HeadAndUnitMask;
    DSK *disk = drives[current_drive].disk_image;

    if (!disk || disk->write_protected) {
        status |= St3WriteProtected | St3TwoSide;
    }

    if (drive_ready(current_drive) && !drives[current_drive].seek_t_states_left) {
        status |= St3Ready;
    }

    if (drives[current_drive].current_track == 0) {
        status |= St3TrackZero;
    }

    result_bytes[ResST3] = status;
    enter_result();
}

void FDC::start_recalibrate() {
    command_bytes[SeekCylinder] = 0;
    start_seek();
}

void FDC::prepare_read_track_sector(uint64_t not_before) {
    byte drive, track, side, sector;

    drive = current_drive;
    track = drives[drive].current_track;
    side = drives[drive].selected_head;
    sector = drives[drive].sector_index;
    DSK *disk = drives[drive].disk_image;

    if (!disk) {
        abort_transfer(St0AbnormalNotReady, 0);
        return;
    }
    const auto& id = disk->tracks[track][side].sectors[sector];
    if (id.C != command_bytes[CmdC] || id.H != command_bytes[CmdH] ||
        id.R != command_bytes[CmdR] || id.N != command_bytes[CmdN]) {
        result_bytes[ResST1] |= St1NoData;
    }

    result_bytes[ResST2] &= ~St2ControlMark;
    result_bytes[ResST1] |= id.ST1 & SectorReadST1Mask;
    result_bytes[ResST2] |= id.ST2 & ReadTrackST2Mask;

    const auto layout = make_track_layout(*disk, track, side);
    sector_id_at = next_sector_id(not_before, layout.id_offset_t_states[sector]);
    if (!stop_on_missing_data_mark()) {
        prepare_sector_transfer(disk, track, side, sector);
    }
}

void FDC::update_states(int t_states) {
    const uint64_t end = clock_t_states + t_states;
    const uint64_t ready_at = motor_ready_at();
    if (motor_on && clock_t_states < ready_at && end >= ready_at) {
        if (drives[0].disk_image) {
            flags |= FlagStatusDriveA;
        }
        if (drives[1].disk_image) {
            flags |= FlagStatusDriveB;
        }
    }
    if (seek_busy_drive_bits) {
        for (DriveState& drive : drives) {
            if (drive.seek_t_states_left > 0) {
                drive.seek_t_states_left -= t_states;
                if (drive.seek_t_states_left <= 0) {
                    drive.seek_t_states_left = 0;
                    drive.current_track = drive.new_track;
                }
            }
        }
    }
    if (phase == PhaseExecute) {
        // In the sector-data model the read latch holds its byte until the
        // next media byte would replace it. Writes and scans need setup time.
        const int service_window = active_command.transfer_direction == DirectionFDCtoCPU
            ? MfmByteTStates : MfmWriteServiceWindow;
        if (pending_result_at && pending_result_at <= end) {
            clock_t_states = pending_result_at;
            enter_result();
        } else if (!pending_result_at && transfer.ready_at + service_window <= end) {
            clock_t_states = transfer.ready_at + service_window;
            const bool final_data_byte = transfer.bytes_remaining == 1 &&
                active_command.kind != Command::FormatTrack && !(flags & FlagScan);
            // The 765A does not report OR for the final byte of a data sector.
            abort_transfer(St0AbnormalTermination, final_data_byte ? 0 : St1Overrun);
        }
    }
    clock_t_states = end;
    if (!seek_audio[0].pending.empty()) {
        update_seek_sounds(0);
    }
    if (!seek_audio[1].pending.empty()) {
        update_seek_sounds(1);
    }
}

byte FDC::read_fdc_data() {
    if (phase == PhaseResult && clock_t_states >= host_ready_at) {
        return read_result_byte();
    }
    if (phase == PhaseExecute && !pending_result_at && clock_t_states >= transfer.ready_at &&
        active_command.transfer_direction == DirectionFDCtoCPU) {
        return read_execution_byte();
    }
    return 0xff;
}

byte FDC::read_result_byte() {
    host_ready_at = clock_t_states + HostByteDelay;
    const byte value = result_bytes[result_bytes_read++];
    if (result_bytes_read == active_command.result_length) {
        flags &= ~FlagScan;
        result_bytes_read = 0;
        phase = PhaseCommand;
        activity_led_on = 0;
        drives[current_drive].led_on = false;
    }
    return value;
}

byte FDC::read_execution_byte() {
    const byte value = *transfer.cursor++;
    if (transfer.cursor == transfer.end) {
        transfer.cursor = transfer.begin;
    }
    transfer.ready_at += MfmByteTStates;
    if (--transfer.bytes_remaining == 0) {
        finish_read_sector();
    }
    return value;
}

void FDC::finish_read_sector() {
    DriveState& drive = drives[current_drive];
    ++drive.sector_index;
    if (active_command.kind == Command::ReadTrack) {
        --command_bytes[CmdEOT];
        if (command_bytes[CmdEOT]) {
            DSK *disk = drive.disk_image;
            if (!disk || drive.sector_index >= disk->tracks[drive.current_track][drive.selected_head].number_of_sectors) {
                drive.sector_index = 0;
            }
            ++command_bytes[CmdR];
            prepare_read_track_sector(load_head());
            return;
        }
    } else if (!(result_bytes[ResST1] & ReadStopsOnST1Mask) &&
               !(result_bytes[ResST2] & SectorReadST2Mask)) {
        if (command_bytes[CmdR] != command_bytes[CmdEOT]) {
            ++command_bytes[CmdR];
            start_read_data();
            return;
        }
        if (advance_multitrack_head()) {
            start_read_data();
            return;
        }
    }

    set_read_completion_status();
    copy_command_chrn_to_result();
    enter_result();
}

void FDC::write_fdc_data(byte value) {
    if (phase == PhaseCommand && clock_t_states >= host_ready_at) {
        host_ready_at = clock_t_states + HostByteDelay;
        receive_command_byte(value);
    } else if (phase == PhaseExecute && !pending_result_at && clock_t_states >= transfer.ready_at &&
               active_command.transfer_direction == DirectionCPUtoFDC) {
        write_execution_byte(value);
    }
}

void FDC::receive_command_byte(byte value) {
    if (command_bytes_received == 0) {
        constexpr byte invalid_command_index = std::size(command_definitions);
        // Decode the opcode and its modifier bits with a single table lookup.
        static constexpr auto opcode_index = [] {
            std::array<byte, 256> lookup{};
            for (size_t opcode = 0; opcode < lookup.size(); ++opcode) {
                byte index = 0;
                for (; index < invalid_command_index; ++index) {
                    const auto& command = command_definitions[index];
                    if ((opcode & ~command.allowed_modifiers) == command.opcode) {
                        break;
                    }
                }
                lookup[opcode] = index;
            }
            return lookup;
        }();

        flags &= ~FlagSkip;
        const byte index = opcode_index[value];
        if (index == invalid_command_index) {
            result_bytes[ResST0] = St0InvalidCommand;
            active_command.result_length = 1;
            active_command.kind = Command::Unknown;
            enter_result();
            return;
        }
        active_command = command_definitions[index];
        if (value & SkipMismatchedMark) {
            flags |= FlagSkip;
        }
        value &= ~SkipMismatchedMark;
    }

    command_bytes[command_bytes_received++] = value;
    if (command_bytes_received == active_command.command_length) {
        command_bytes_received = 0;
        phase = PhaseExecute;
        (this->*active_command.handler)();
    }
}

void FDC::write_execution_byte(byte value) {
    transfer.ready_at += MfmByteTStates;
    if (flags & FlagScan) {
        compare_scan_byte(value);
        ++transfer.cursor;
    } else {
        if (active_command.kind != Command::FormatTrack) {
            DriveState& drive = drives[current_drive];
            DSK *disk = drive.disk_image;
            if (transfer.write_mark_pending) {
                auto& sector = disk->tracks[drive.current_track][drive.selected_head].sectors[drive.sector_index];
                sector.ST1 = 0;
                sector.ST2 = active_command.kind == Command::WriteDeletedData ? St2ControlMark : 0;
                transfer.write_mark_pending = false;
            }
            disk->modified = true;
            // A physical write updates the same field represented by every weak-sector copy.
            for (size_t copy = 1; copy < transfer.write_copies; ++copy) {
                transfer.cursor[copy * (transfer.end - transfer.begin)] = value;
            }
        }
        *transfer.cursor++ = value;
    }

    if (transfer.cursor == transfer.end) {
        transfer.cursor = transfer.begin;
    }
    if (--transfer.bytes_remaining == 0) {
        finish_write_transfer();
    }
}

void FDC::compare_scan_byte(byte value) {
    const byte disk_byte = *transfer.cursor;
    if (value == 0xff || disk_byte == 0xff || value == disk_byte) {
        return;
    }
    result_bytes[ResST2] &= ~St2ScanEqualHit;
    if (active_command.kind == Command::ScanEqual ||
        (active_command.kind == Command::ScanLowOrEqual && disk_byte > value) ||
        (active_command.kind == Command::ScanHighOrEqual && disk_byte < value)) {
        flags |= FlagScanFailed;
    }
}

void FDC::finish_write_transfer() {
    if (flags & FlagScan) {
        const bool crc_error = (result_bytes[ResST1] & St1DataError) ||
            (result_bytes[ResST2] & St2DataErrorInDataField);
        const bool deleted = (result_bytes[ResST2] & St2ControlMark) && !(flags & FlagSkip);
        const int next_sector = command_bytes[CmdR] + command_bytes[ScanStepIndex];
        if (crc_error) {
            result_bytes[ResST0] |= St0AbnormalTermination;
            copy_command_chrn_to_result();
            enter_result();
        } else if ((flags & FlagScanFailed) && !deleted && next_sector <= command_bytes[CmdEOT]) {
            command_bytes[CmdR] = next_sector;
            prepare_scan_sector();
        } else if ((flags & FlagScanFailed) && !deleted && command_bytes[CmdR] < command_bytes[CmdEOT]) {
            finish_scan_at_index(clock_t_states);
        } else if ((flags & FlagScanFailed) && !deleted && advance_multitrack_head()) {
            const byte control_mark = result_bytes[ResST2] & St2ControlMark;
            start_scan();
            result_bytes[ResST2] |= control_mark;
        } else {
            if (flags & FlagScanFailed) {
                result_bytes[ResST2] |= St2ScanNotSatisfied;
            }
            copy_command_chrn_to_result();
            enter_result();
        }
    } else if (command_bytes[CmdCode] == 0x4d) {
        finish_format_track();
    } else if (command_bytes[CmdR] != command_bytes[CmdEOT]) {
        ++command_bytes[CmdR];
        prepare_write_sector();
    } else if (advance_multitrack_head()) {
        start_write_data();
    } else {
        result_bytes[ResST0] |= St0AbnormalTermination;
        result_bytes[ResST1] |= St1EndOfCylinder;
        copy_command_chrn_to_result();
        enter_result();
    }
}

void FDC::finish_scan_at_index(uint64_t at) {
    result_bytes[ResST0] |= St0AbnormalTermination;
    result_bytes[ResST1] = St1EndOfCylinder;
    result_bytes[ResST2] = (result_bytes[ResST2] & St2ControlMark) | St2ScanNotSatisfied;
    copy_command_chrn_to_result();
    wait_for_result(index_after(at));
}

bool FDC::advance_multitrack_head() {
    if (!(command_bytes[CmdCode] & MultiTrack) || (command_bytes[CmdUnit] & 4)) {
        return false;
    }
    command_bytes[CmdUnit] |= 4;
    command_bytes[CmdH] = 1;
    command_bytes[CmdR] = 1;
    return true;
}

void FDC::finish_format_track() {
    const byte sector_count = command_bytes[FormatSectorCount];
    const DriveState& drive = drives[current_drive];
    drive.disk_image->format_track(drive.current_track, drive.selected_head, command_bytes[FormatSizeCode],
                                   sector_count, command_bytes[FormatGap], command_bytes[FormatFiller], format_ids);
    memcpy(&result_bytes[ResC], format_ids + (sector_count - 1) * 4, 4);
    enter_result();
}
