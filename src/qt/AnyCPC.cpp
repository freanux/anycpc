#include "AnyCPC.hpp"
#include "MemoryReader.hpp"
#include "FileReader.hpp"
#include <QImage>
#include <QString>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <fstream>
#include <cstdio>
#include <iostream>
#include <limits>
#include <zlib.h>

#include <fstream>
#include <optional>
#include <memory>
#include <sstream>

namespace {

    constexpr char BreakpointFileMagic[] = {'B', 'R', 'K', 'P'};

    void save_breakpoint_file(const std::string& filename,
                              const std::vector<byte>& metadata) {
        const uLong source_size = static_cast<uLong>(metadata.size());
        std::vector<byte> compressed(compressBound(source_size));
        uLongf compressed_size = static_cast<uLongf>(compressed.size());
        const int result = compress2(
            compressed.data(), &compressed_size, metadata.data(), source_size,
            Z_DEFAULT_COMPRESSION);
        if (result != Z_OK) {
            throw Exception("Cannot compress breakpoint data.");
        }

        std::ofstream output(filename, std::ios::binary | std::ios::trunc);
        if (!output) {
            throw Exception("Cannot open breakpoint file for writing.");
        }
        output.write(BreakpointFileMagic, sizeof(BreakpointFileMagic));
        output.write(reinterpret_cast<const char *>(compressed.data()),
                     static_cast<std::streamsize>(compressed_size));
        if (!output) {
            throw Exception("Cannot write breakpoint file.");
        }
    }

    std::vector<byte> load_breakpoint_file(const std::string& filename) {
        std::ifstream input(filename, std::ios::binary | std::ios::ate);
        if (!input) {
            throw Exception("Cannot open breakpoint file.");
        }
        const std::streamoff length = input.tellg();
        if (length <= static_cast<std::streamoff>(sizeof(BreakpointFileMagic)) ||
            length - static_cast<std::streamoff>(sizeof(BreakpointFileMagic)) >
                static_cast<std::streamoff>(std::numeric_limits<uInt>::max())) {
            throw Exception("Invalid breakpoint file.");
        }
        std::vector<byte> file_data(static_cast<std::size_t>(length));
        input.seekg(0);
        input.read(reinterpret_cast<char *>(file_data.data()), length);
        if (!input || std::memcmp(file_data.data(), BreakpointFileMagic,
                                  sizeof(BreakpointFileMagic)) != 0) {
            throw Exception("Invalid breakpoint file.");
        }

        std::vector<byte> metadata(Memory::DebugMetadataSize);
        z_stream stream{};
        stream.next_in = file_data.data() + sizeof(BreakpointFileMagic);
        stream.avail_in = static_cast<uInt>(
            file_data.size() - sizeof(BreakpointFileMagic));
        stream.next_out = metadata.data();
        stream.avail_out = static_cast<uInt>(metadata.size());

        if (inflateInit(&stream) != Z_OK) {
            throw Exception("Cannot initialise breakpoint decompression.");
        }
        const int result = inflate(&stream, Z_FINISH);
        const bool valid = result == Z_STREAM_END &&
                           stream.total_out == metadata.size() &&
                           stream.avail_in == 0;
        inflateEnd(&stream);
        if (!valid) {
            throw Exception("Invalid breakpoint file.");
        }
        return metadata;
    }
}

AnyCPC::AnyCPC(Resources& res, CpcInputQueue& input_queue,
             CpcFrameExchange& frame_exchange,
             EmulationCommandQueue& emulation_command_queue,
             FrameReadyCallback frame_ready_callback, UiStateCallback callback,
             MessageBoxCallback msgbox_callback,
             DiskChangedCallback disk_changed_callback,
             TapeChangedCallback tape_changed_callback,
             MachineConfigurationCallback machine_configuration_callback,
             JoystickStateCallback joystick_state_callback,
             RuntimeStatusCallback runtime_status_callback)
    : CPC(),
    res(res), input_queue(input_queue), frame_exchange(frame_exchange),
    emulation_command_queue(emulation_command_queue),
    frame_ready_callback(std::move(frame_ready_callback)),
    ui_state_callback(std::move(callback)), msgbox_callback(std::move(msgbox_callback)),
    disk_changed_callback(std::move(disk_changed_callback)),
    tape_changed_callback(std::move(tape_changed_callback)),
    machine_configuration_callback(std::move(machine_configuration_callback)),
    joystick_state_callback(std::move(joystick_state_callback)),
    runtime_status_callback(std::move(runtime_status_callback)),
    alc_device(0), alc_context(0),
    alc_sound_source(0), alc_wave_buffer_sz(0),
    timer(0.0f),
    scanline_intensity(MonitorSettings{}.scanline_intensity), rgb_shift(0.75f),
    monitor_snow(0.075f), long_wave_distortion(0.125f),
    short_wave_distortion(0.45f), contrast(1.0f), brightness(0.0f),
    cornersize(0.1f), cornersmooth(360.0f), curvature(0.5f), vertical_hold(0),
    monitor_type(MonitorType::CtmColour),
    emulation_speed_settings(), num_wave_buffers(4),
    alc_sound_buffers(0), debugger_disassembly_address(0),
    debugger_disassembly_line_count(DebuggerDisassemblyLineCount), debugger_stack_address(0),
    debugger_stack_line_count(DebuggerStackLineCount), debugger_hexdump_address(0),
    debugger_hexdump_line_count(DebuggerHexdumpLineCount), debugger_disc_view()
{
    try {
        init_main();
    } catch (...) {
        destroy_object();
        throw;
    }
}

AnyCPC::~AnyCPC() {
    destroy_object();
}

void AnyCPC::set_monitor_type(MonitorType type) {
    if (monitor_type != type) ++phosphor_generation;
    monitor_type = type;
}

MonitorType AnyCPC::get_monitor_type() const {
    return monitor_type;
}

void AnyCPC::set_monitor_settings(const MonitorSettings& settings) {
    if (std::isfinite(settings.gt_beam_fwhm)) {
        gt_beam_fwhm = std::clamp(settings.gt_beam_fwhm, GtBeamFwhmMin, GtBeamFwhmMax);
    }
    ctm_mask = settings.ctm_mask;
    monitor_aperture = settings.aperture;
    set_brightness(settings.brightness);
    set_contrast(settings.contrast);
    const int new_vertical_hold = std::clamp(settings.vertical_hold, -45, 85);
    if (vertical_hold != new_vertical_hold || rgb_shift != settings.rgb_shift ||
        phosphor_persistence != settings.phosphor_persistence) {
        ++phosphor_generation;
    }
    phosphor_persistence = settings.phosphor_persistence;
    vertical_hold = new_vertical_hold;
    set_vhold(vertical_hold);
    set_scanline_intensity(settings.scanline_intensity);
    set_rgb_shift(settings.rgb_shift);
    set_monitor_snow(settings.monitor_snow);
    set_long_wave_distortion(settings.long_wave_distortion);
    set_short_wave_distortion(settings.short_wave_distortion);
    set_curvature(std::clamp(settings.curvature, 0.0f, 1.0f));
    set_cornersize(settings.border_rounding);
    set_cornersmooth(settings.corner_smoothness);
}

void AnyCPC::set_model_type(ModelType type) {
    apply_machine_configuration(model_configuration(type));
}

ModelType AnyCPC::get_model_type() const {
    return machine_configuration.model;
}

void AnyCPC::apply_machine_configuration(MachineConfiguration configuration) {
    if (configuration.roms != machine_configuration.roms) {
        std::array<std::optional<Memory::RomImage>, 17> images;
        for (size_t index = 0; index < configuration.roms.size(); ++index) {
            const RomSource& source = configuration.roms[index];
            if (source.type == RomSourceType::BuiltIn) {
                images[index] = Memory::read_rom(res.get_plain(source.name.c_str()));
            } else if (source.type == RomSourceType::File) {
                images[index] = Memory::read_rom(FileReader(source.name.c_str()));
            }
        }

        clear_rom(Memory::OsRom);
        clear_rom(Memory::ExpansionRomBegin, true);
        if (images[0]) {
            load_rom(Memory::OsRom, *images[0], false);
        }
        for (size_t rom = 0; rom + 1 < images.size(); ++rom) {
            if (images[rom + 1]) {
                load_rom(Memory::ExpansionRomBegin + static_cast<int>(rom), *images[rom + 1], rom == 0);
            }
        }
        clear_walkpoints();
    }

    switch (configuration.memory) {
        case MemorySize::K64: set_memory_type(CPC::MemoryType::Mem64k); break;
        case MemorySize::K128: set_memory_type(CPC::MemoryType::Mem128k); break;
        case MemorySize::K576: set_memory_type(CPC::MemoryType::Mem576k); break;
    }
    machine_configuration = std::move(configuration);
}

bool AnyCPC::try_apply_machine_configuration(const MachineConfiguration& configuration) {
    try {
        apply_machine_configuration(configuration);
        return true;
    } catch (const std::exception& error) {
        request_msgbox(MessageBoxIcon::Critical, "Cannot apply machine configuration", error.what());
    } catch (...) {
        request_msgbox(MessageBoxIcon::Critical, "Cannot apply machine configuration",
                       "Unknown error while reading ROM image.");
    }
    return false;
}

void AnyCPC::set_scanline_intensity(float v) {
    if (v < 0.0f) v = 0.0f;
    if (v > 1.0f) v = 1.0f;
    scanline_intensity = v;
}

float AnyCPC::get_scanline_intensity() const {
    return scanline_intensity;
}

void AnyCPC::set_rgb_shift(float v) {
    if (v < 0.0f) v = 0.0f;
    if (v > 2.0f) v = 2.0f;
    rgb_shift = v;
}

float AnyCPC::get_rgb_shift() const {
    return rgb_shift;
}

void AnyCPC::set_monitor_snow(float v) {
    if (v < 0.0f) v = 0.0f;
    if (v > 0.25f) v = 0.25f;
    monitor_snow = v;
}

float AnyCPC::get_monitor_snow() const {
    return monitor_snow;
}

void AnyCPC::set_long_wave_distortion(float v) {
    if (v < 0.0f) v = 0.0f;
    if (v > 2.0f) v = 2.0f;
    long_wave_distortion = v;
}

float AnyCPC::get_long_wave_distortion() const {
    return long_wave_distortion;
}

void AnyCPC::set_short_wave_distortion(float v) {
    if (v < 0.0f) v = 0.0f;
    if (v > 2.0f) v = 2.0f;
    short_wave_distortion = v;
}

float AnyCPC::get_short_wave_distortion() const {
    return short_wave_distortion;
}

void AnyCPC::set_contrast(float v) {
    if (v < 0.0f) v = 0.0f;
    if (v > 2.0f) v = 2.0f;
    contrast = v;
}

float AnyCPC::get_contrast() const {
    return contrast;
}

void AnyCPC::set_brightness(float v) {
    if (v < -0.5f) v = -0.5f;
    if (v > 0.5f) v = 0.5f;
    brightness = v;
}

float AnyCPC::get_brightness() const {
    return brightness;
}

void AnyCPC::set_cornersize(float v) {
    if (v < 0.005f) v = 0.005f;
    if (v > 1.0f) v = 1.0f;
    cornersize = v;
}

float AnyCPC::get_cornersize() const {
    return cornersize;
}

void AnyCPC::set_cornersmooth(float v) {
    if (v < 50.0f) v = 50.0f;
    if (v > 360.0f) v = 360.0f;
    cornersmooth = v;
}

float AnyCPC::get_cornersmooth() const {
    return cornersmooth;
}

void AnyCPC::set_curvature(float v) {
    if (v < 0.0f) v = 0.0f;
    if (v > 10.0f) v = 10.0f;
    curvature = v;
}

float AnyCPC::get_curvature() const {
    return curvature;
}

void AnyCPC::set_emulation_speed(const EmulationSpeedSettings& settings) {
    EmulationSpeedSettings normalized = settings;
    normalized.percent = std::clamp(normalized.percent, 25, 500);
    const float speed = static_cast<float>(normalized.percent) / 100.0f;
    const int new_num_wave_buffers = std::max(
        3, static_cast<int>(std::round(4.0f * speed)));
    const bool mode_changed =
        normalized.insane_mode != emulation_speed_settings.insane_mode;

    if (normalized.insane_mode) {
        if (mode_changed) alSourceStop(alc_sound_source);
    } else if (mode_changed || new_num_wave_buffers != num_wave_buffers) {
        // delete_wave_stream() must still see the count belonging to the old
        // allocation before num_wave_buffers receives its new value.
        delete_wave_stream();
        num_wave_buffers = new_num_wave_buffers;
        create_wave_buffer();
    }

    emulation_speed_settings = normalized;
    PSG8912::rewind_buffer();
    if (!normalized.insane_mode) {
        alSourcef(alc_sound_source, AL_PITCH, speed);
    }
}

bool AnyCPC::is_emulation_throttled() const {
    return !emulation_speed_settings.insane_mode;
}

void AnyCPC::close_joysticks() {
    for (const OpenJoystick& joystick : joysticks) {
        if (joystick.handle) SDL_JoystickClose(joystick.handle);
    }
    joysticks.clear();
}

void AnyCPC::grab_joysticks() {
    close_joysticks();
    std::map<std::string, int> occurrences;
    const int count = SDL_NumJoysticks();
    for (int index = 0; index < count; ++index) {
        SDL_Joystick *handle = SDL_JoystickOpen(index);
        if (!handle) continue;
        if (SDL_JoystickNumAxes(handle) < 2) {
            SDL_JoystickClose(handle);
            continue;
        }
        char guid_text[33]{};
        SDL_JoystickGetGUIDString(SDL_JoystickGetGUID(handle), guid_text,
                                  static_cast<int>(sizeof(guid_text)));
        const std::string guid(guid_text);
        joysticks.push_back({handle, SDL_JoystickInstanceID(handle), guid,
                             occurrences[guid]++});
    }
    publish_joystick_state();
}

int AnyCPC::configured_port(SDL_JoystickID instance_id) const
{
    const auto device = std::find_if(
        joysticks.cbegin(), joysticks.cend(),
        [instance_id](const OpenJoystick& joystick) {
            return joystick.instance_id == instance_id;
        });
    if (device == joysticks.cend()) return -1;
    for (int port = 0; port < static_cast<int>(joystick_configurations.size()); ++port) {
        const JoystickConfiguration& configuration = joystick_configurations[port];
        if (configuration.enabled && configuration.device_guid == device->guid &&
            configuration.device_occurrence == device->occurrence) return port;
    }
    return -1;
}

void AnyCPC::release_joystick_port(int port)
{
    if (port < 0 || port > 1) return;
    const std::array<byte, 6> keys = port == 0
        ? std::array<byte, 6>{KeyJoy0Up, KeyJoy0Down, KeyJoy0Left,
                              KeyJoy0Right, KeyJoy0Fire1, KeyJoy0Fire2}
        : std::array<byte, 6>{Key6Joy1Up, Key5Joy1Down, KeyRJoy1Left,
                              KeyTJoy1Right, KeyFJoy1Fire1, KeyGJoy1Fire2};
    for (byte key : keys) Keyboard::matrix[key >> 4] |= keyboard_matrix_bit_masks[key & 7];
}

void AnyCPC::publish_joystick_state()
{
    JoystickSnapshot snapshot;
    for (const OpenJoystick& joystick : joysticks) {
        JoystickDeviceState state;
        state.instance_id = joystick.instance_id;
        state.guid = joystick.guid;
        state.occurrence = joystick.occurrence;
        const char *name = SDL_JoystickName(joystick.handle);
        state.name = name ? name : "Joystick";
        const int axes = SDL_JoystickNumAxes(joystick.handle);
        for (int axis = 0; axis < axes; ++axis) {
            state.axes.push_back(SDL_JoystickGetAxis(joystick.handle, axis));
        }
        const int buttons = SDL_JoystickNumButtons(joystick.handle);
        for (int button = 0; button < buttons; ++button) {
            state.buttons.push_back(SDL_JoystickGetButton(joystick.handle, button) != 0);
        }
        snapshot.devices.push_back(std::move(state));
    }
    joystick_state_callback(snapshot);
}

void AnyCPC::publish_runtime_status()
{
    EmulationRuntimeStatus status;
    status.drive_active = {
        is_fdd_led_on(0), is_fdd_led_on(1)
    };
    status.keyboard_layer = keyboard_layer;
    status.emulation_speed_percent = disp_emulation_speed;
    status.fps = disp_fps_counter;
    status.insane_mode = emulation_speed_settings.insane_mode;

    if (runtime_status_published && status == last_runtime_status) return;

    last_runtime_status = status;
    runtime_status_published = true;
    if (runtime_status_callback) runtime_status_callback(status);
}

void AnyCPC::process_pending_commands(bool wait) {
    if (wait) {
        process_command(emulation_command_queue.wait_pop());
    }
    while (auto message = emulation_command_queue.try_pop()) process_command(*message);
}

void AnyCPC::wait_for_emulation_event() {
    // Recheck the queue if OpenAL misses a completion notification.
    emulation_command_queue.wait_for_activity(std::chrono::milliseconds{100});
}

void AnyCPC::state_changed() {
    if (gdb_controller) gdb_controller->state_changed();
    if (get_execution_mode() == CPC::ExecutionMode::Paused) {
        if (!disassembly_contains_address(debugger_disassembly_address, reg_PC,
                                          debugger_disassembly_line_count)) {
            debugger_disassembly_address = reg_PC;
        }
        if (!stack_contains_address(debugger_stack_address, reg_SP,
                                    debugger_stack_line_count)) {
            debugger_stack_address = reg_SP;
        }
    }
    publish_ui_state();
}

void AnyCPC::render(RenderMode render_mode) {
    publish_display(render_mode, render_mode == RenderModeFrame);
}

void AnyCPC::publish_display(RenderMode render_mode, bool completed_frame) {
    process_keyboard_events();

    // add timer for flickering
    timer += 0.025f;
    if (timer > 99999.0f) {
        timer -= 99999.0f;
    }

    std::vector<ScreenshotRequest> screenshots;
    screenshots.swap(pending_screenshots);
    std::vector<std::string> display_screenshots;
    for (ScreenshotRequest& request : screenshots) {
        if (request.raw) {
            save_raw_screenshot(request.filename);
        } else {
            display_screenshots.push_back(std::move(request.filename));
        }
    }

    const BeamPosition beam_position = get_beam_position();
    CpcPresentationFrame frame;
    frame.timer = timer;
    frame.monitor_type = monitor_type;
    frame.gt_beam_fwhm = gt_beam_fwhm;
    frame.ctm_mask = ctm_mask;
    frame.aperture = monitor_aperture.effective(monitor_type, CRTC::VideoWidth);
    // A debugger frame can be coalesced before the GUI sees it.
    if (render_mode == RenderModeDebugger) ++phosphor_generation;
    frame.phosphor_generation = phosphor_generation;
    frame.phosphor_persistence = phosphor_persistence;
    frame.scanline_intensity = scanline_intensity;
    frame.rgb_shift = rgb_shift;
    frame.monitor_snow = monitor_snow;
    frame.long_wave_distortion = long_wave_distortion;
    frame.short_wave_distortion = short_wave_distortion;
    frame.contrast = contrast;
    frame.brightness = brightness;
    frame.cornersize = cornersize;
    frame.cornersmooth = cornersmooth;
    frame.curvature = curvature;
    frame.show_beam = render_mode == RenderModeDebugger;
    frame.beam_x = static_cast<float>(beam_position.x);
    frame.beam_y = static_cast<float>(beam_position.y) + 0.5f;
    if (frame_exchange.publish(VDU::video, frame,
                               std::move(display_screenshots), completed_frame) &&
        frame_ready_callback) {
        frame_ready_callback();
    }

    publish_runtime_status();


    bool joystick_state_changed = false;
    bool joystick_devices_changed = false;
    const auto set_key = [this](byte key, bool pressed) {
        if (pressed) Keyboard::matrix[key >> 4] &= ~keyboard_matrix_bit_masks[key & 7];
        else Keyboard::matrix[key >> 4] |= keyboard_matrix_bit_masks[key & 7];
    };
    const auto port_keys = [](int port) {
        return port == 0
            ? std::array<byte, 6>{KeyJoy0Up, KeyJoy0Down, KeyJoy0Left,
                                  KeyJoy0Right, KeyJoy0Fire1, KeyJoy0Fire2}
            : std::array<byte, 6>{Key6Joy1Up, Key5Joy1Down, KeyRJoy1Left,
                                  KeyTJoy1Right, KeyFJoy1Fire1, KeyGJoy1Fire2};
    };
    while (SDL_PollEvent(&event)) {
        switch (event.type) {
            case SDL_JOYAXISMOTION: {
                joystick_state_changed = true;
                const int port = configured_port(event.jaxis.which);
                if (port < 0 || is_autotype_active()) break;
                const JoystickConfiguration& configuration = joystick_configurations[port];
                const auto keys = port_keys(port);
                if (event.jaxis.axis == configuration.horizontal_axis) {
                    int axis = event.jaxis.value;
                    if (configuration.invert_horizontal) axis = -axis;
                    set_key(keys[2], axis < -configuration.dead_zone_horizontal);
                    set_key(keys[3], axis > configuration.dead_zone_horizontal);
                }
                if (event.jaxis.axis == configuration.vertical_axis) {
                    int axis = event.jaxis.value;
                    if (configuration.invert_vertical) axis = -axis;
                    set_key(keys[0], axis < -configuration.dead_zone_vertical);
                    set_key(keys[1], axis > configuration.dead_zone_vertical);
                }
                break;
            }
            case SDL_JOYBUTTONDOWN:
            case SDL_JOYBUTTONUP: {
                joystick_state_changed = true;
                const int port = configured_port(event.jbutton.which);
                if (port < 0 || is_autotype_active()) break;
                const JoystickConfiguration& configuration = joystick_configurations[port];
                const auto keys = port_keys(port);
                const bool pressed = event.type == SDL_JOYBUTTONDOWN;
                if (event.jbutton.button == configuration.fire_1_button)
                    set_key(keys[4], pressed);
                if (event.jbutton.button == configuration.fire_2_button)
                    set_key(keys[5], pressed);
                break;
            }
            case SDL_JOYDEVICEADDED:
            case SDL_JOYDEVICEREMOVED:
                joystick_devices_changed = true;
                break;
        }
    }
    if (joystick_devices_changed) {
        release_joystick_port(0);
        release_joystick_port(1);
        grab_joysticks();
    } else if (joystick_state_changed) {
        publish_joystick_state();
    }
}

void AnyCPC::save_raw_screenshot(const std::string& filename) {
    static_assert(sizeof(rgb_t) == 3, "rgb_t must contain tightly packed RGB bytes");

    QImage image(VDU::ScreenWidth, VDU::ScreenHeight, QImage::Format_RGB888);
    if (image.isNull()) {
        request_msgbox(MessageBoxIcon::Critical, "Cannot save screenshot",
                       "Cannot allocate the raw screenshot image.");
        return;
    }

    const size_t row_size = static_cast<size_t>(VDU::ScreenWidth) * sizeof(rgb_t);
    for (int y = 0; y < CRTC::VideoHeight; ++y) {
        const auto *source = reinterpret_cast<const unsigned char *>(
            VDU::video + y * VDU::ScreenWidth);
        std::memcpy(image.scanLine(y * 2), source, row_size);
        std::memcpy(image.scanLine(y * 2 + 1), source, row_size);
    }

    if (!image.save(QString::fromUtf8(filename.c_str()), "PNG")) {
        request_msgbox(MessageBoxIcon::Critical, "Cannot save screenshot",
                       "Cannot write the PNG screenshot file.");
    }
}

static constexpr int DriveSampleRate = 44100;

int AnyCPC::load_sound(const DataReader& data, bool loop) {
    bool error = true;
    SoundData sd;

    size_t filelen = data.get_size();
    char *buffer = new char[filelen];
    data.read(buffer, filelen);
    do {
        alGetError();
        alGenBuffers(1, &sd.sound_buffer);
        if (alGetError() != AL_NO_ERROR) break;

        alBufferData(sd.sound_buffer, AL_FORMAT_MONO16, buffer, static_cast<ALsizei>(filelen), DriveSampleRate);
        if (alGetError() != AL_NO_ERROR) break;

        alGenSources(1, &sd.sound_source);
        if (alGetError() != AL_NO_ERROR) break;

        alSourcei(sd.sound_source, AL_BUFFER, sd.sound_buffer);
        if (alGetError() != AL_NO_ERROR) break;

        alSourcef(sd.sound_source, AL_PITCH, 1.0f);
        if (alGetError() != AL_NO_ERROR) break;

        alSourcef(sd.sound_source, AL_GAIN, 1.0f);
        if (alGetError() != AL_NO_ERROR) break;

        if (loop) {
            alSourcei(sd.sound_source, AL_LOOPING, AL_TRUE);
            if (alGetError() != AL_NO_ERROR) break;
        }
        error = false;
    } while (false);
    delete[] buffer;

    if (error) {
        throw InterfaceException("Loading sound failed.");
    }

    sound_datas.push_back(sd);

    return static_cast<int>(sound_datas.size()) - 1;
}

void AnyCPC::play_sound(int identifier) throw () {
    alSourcePlay(sound_datas[identifier].sound_source);
}

void AnyCPC::stop_sound(int identifier) throw () {
    alSourceStop(sound_datas[identifier].sound_source);
}

void AnyCPC::stop_all_sounds() throw () {
    for (SoundDatas::iterator it = sound_datas.begin(); it != sound_datas.end(); it++) {
        alSourceStop(it->sound_source);
    }
}

void AnyCPC::set_sound_volume(int identifier, float value) throw () {
    alSourcef(sound_datas[identifier].sound_source, AL_GAIN, value);
}

void AnyCPC::set_sound_pitch(int identifier, float value) throw () {
    alSourcef(sound_datas[identifier].sound_source, AL_PITCH, value);
}

void AnyCPC::set_wave_volume(float v) throw () {
    alSourcef(alc_sound_source, AL_GAIN, v);
}

bool AnyCPC::are_wave_buffers_processed() const throw () {
    ALint val;
    alGetSourcei(alc_sound_source, AL_BUFFERS_PROCESSED, &val);

    return (val > 0);
}

void AnyCPC::register_wave_events() {
    if (!alIsExtensionPresent("AL_SOFT_events")) {
        throw AnyCPCException("AnyCPC requires OpenAL Soft 1.21.0 or later with AL_SOFT_events.");
    }

    const auto set_callback = reinterpret_cast<LPALEVENTCALLBACKSOFT>(alGetProcAddress("alEventCallbackSOFT"));
    const auto control_events = reinterpret_cast<LPALEVENTCONTROLSOFT>(alGetProcAddress("alEventControlSOFT"));
    if (!set_callback || !control_events) {
        throw AnyCPCException("OpenAL did not provide the AL_SOFT_events functions.");
    }

    const ALenum event_type = AL_EVENT_TYPE_BUFFER_COMPLETED_SOFT;
    set_callback(wave_event_callback, this);
    set_wave_event_callback = set_callback;
    control_events(1, &event_type, AL_TRUE);
    if (alGetError() != AL_NO_ERROR) {
        throw AnyCPCException("Cannot enable OpenAL audio buffer notifications.");
    }
}

void AL_APIENTRY AnyCPC::wave_event_callback(ALenum type, ALuint source, ALuint,
                                           ALsizei, const ALchar*, void* user_data) noexcept {
    auto& cpc = *static_cast<AnyCPC*>(user_data);
    if (type == AL_EVENT_TYPE_BUFFER_COMPLETED_SOFT &&
        source == cpc.wave_event_source.load(std::memory_order_relaxed)) {
        cpc.emulation_command_queue.signal_activity();
    }
}

void AnyCPC::requeue_wave_buffers(int buffer_size) throw () {
    // requeue
    ALuint buffer;
    alSourceUnqueueBuffers(alc_sound_source, 1, &buffer);
    alBufferData(buffer, alc_format, wave_buffer, buffer_size, frequency);
    alSourceQueueBuffers(alc_sound_source, 1, &buffer);

    // source should keep in playing
    ALint val;
    alGetSourcei(alc_sound_source, AL_SOURCE_STATE, &val);
    if (val != AL_PLAYING) {
        alSourcePlay(alc_sound_source);
    }
}

void AnyCPC::init_main() {
    // init SDL
    if (SDL_Init(SDL_INIT_GAMECONTROLLER)) {
        throw AnyCPCException(SDL_GetError());
    }

    // initialize
    init_keyboard();

    grab_joysticks();

    // initialize OpenAL
    alc_device = alcOpenDevice(0);
    if (!alc_device) throw AnyCPCException("Cannot open the OpenAL audio device.");
    alc_context = alcCreateContext(alc_device, 0);
    if (!alc_context || !alcMakeContextCurrent(alc_context)) {
        throw AnyCPCException("Cannot activate the OpenAL audio context.");
    }
    register_wave_events();
    create_wave_buffer();

    // settings
    set_model_type(DefaultCpcModel);

    // load drive sounds
    const auto load_seek_sample = [this](FDC::DriveSound sound, const char* name) {
        const DataReader& data = res.get_plain(name);
        const auto frames = data.get_size() / sizeof(int16_t);
        load_disk_drive_sound(sound, data, static_cast<double>(frames) / DriveSampleRate);
    };
    load_disk_drive_motor_sound(res.get_plain("sounds/drive_motor.raw"));
    load_seek_sample(FDC::DriveSoundNextTrack, "sounds/next_track.raw");
    load_seek_sample(FDC::DriveSoundPreviousTrack, "sounds/previous_track.raw");
    load_seek_sample(FDC::DriveSoundSeekForwardVeryShort, "sounds/seek_forward_very_short.raw");
    load_seek_sample(FDC::DriveSoundSeekForwardShort, "sounds/seek_forward_short.raw");
    load_seek_sample(FDC::DriveSoundSeekForwardLong, "sounds/seek_forward_long.raw");
    load_seek_sample(FDC::DriveSoundSeekBackVeryShort, "sounds/seek_back_very_short.raw");
    load_seek_sample(FDC::DriveSoundSeekBackShort, "sounds/seek_back_short.raw");
    load_seek_sample(FDC::DriveSoundSeekBackLong, "sounds/seek_back_long.raw");
}


void AnyCPC::init_keyboard() {
    for (KeyMap& translation : keyboard_translations) translation.clear();
    for (size_t cpc_key = 0;
         cpc_key < keyboard_configuration.mapping.size(); ++cpc_key) {
        for (int layer = 0; layer < 2; ++layer) {
            for (const HostKey& host_key :
                 keyboard_configuration.mapping[cpc_key][layer]) {
                if (host_key.is_assigned()) {
                    keyboard_translations[layer][host_key.scan_code] =
                        static_cast<byte>(cpc_key);
                }
            }
        }
    }
}

int AnyCPC::translate_key(const CpcKeyEvent& event) const {
    const KeyMap& translation = keyboard_translations[keyboard_layer];
    const auto it = translation.find(event.scan_code);

    if (it == translation.end()) {
        return -1;
    }

    return it->second;
}

void AnyCPC::process_keyboard_events() {
    const auto events = input_queue.take();

    if (is_autotype_active()) {
        return;
    }

    for (const CpcKeyEvent& event : events) {
        if (event.keyboard_layer_toggle) {
            if (event.pressed) {
                reset_matrix();
                keyboard_layer = 1 - keyboard_layer;
            }
            continue;
        }
        const int value = translate_key(event);

        if (value < 0) {
            continue;
        }

        const byte mask = keyboard_matrix_bit_masks[value & 7];

        if (event.pressed) {
            Keyboard::matrix[value >> 4] &= static_cast<byte>(~mask);
        } else {
            Keyboard::matrix[value >> 4] |= mask;
        }
    }
}

EmulationUiState AnyCPC::create_ui_state() {
    EmulationUiState state;
    state.execution_mode = get_execution_mode();
    state.gdb_attached = gdb_controller.has_value();
    state.disk_a_inserted = is_disk_inserted(0);
    state.disk_b_inserted = is_disk_inserted(1);
    for (int drive = 0; drive < 2; ++drive) {
        const DSK *disk = get_disk(drive);
        state.disk_write_protected[drive] =
            disk && disk->is_write_protected();
    }
    state.model_type = get_model_type();
    state.computer_brand = static_cast<ComputerBrand>(get_cpc_brand());
    switch (get_memory_type()) {
        case CPC::MemoryType::Mem64k: state.memory_size = MemorySize::K64; break;
        case CPC::MemoryType::Mem128k: state.memory_size = MemorySize::K128; break;
        case CPC::MemoryType::Mem576k: state.memory_size = MemorySize::K576; break;
    }
    state.monitor_type = monitor_type;
    state.monitor_settings.gt_beam_fwhm = gt_beam_fwhm;
    state.monitor_settings.ctm_mask = ctm_mask;
    state.monitor_settings.aperture = monitor_aperture;
    state.monitor_settings.brightness = brightness;
    state.monitor_settings.contrast = contrast;
    state.monitor_settings.vertical_hold = vertical_hold;
    state.monitor_settings.scanline_intensity = scanline_intensity;
    state.monitor_settings.rgb_shift = rgb_shift;
    state.monitor_settings.monitor_snow = monitor_snow;
    state.monitor_settings.long_wave_distortion = long_wave_distortion;
    state.monitor_settings.short_wave_distortion = short_wave_distortion;
    state.monitor_settings.curvature = curvature;
    state.monitor_settings.border_rounding = cornersize;
    state.monitor_settings.corner_smoothness = cornersmooth;
    state.monitor_settings.phosphor_persistence = phosphor_persistence;
    state.emulation_speed_settings = emulation_speed_settings;
    state.debugger_disassembly_settings = get_disassembly_settings();
    state.debugger_instruction_result = debugger_instruction_result;
    state.tape_inserted = is_tape_inserted();
    state.tape_play_pressed = is_play_pressed();
    state.printer_filename = get_printer_filename();
    state.printer_online = get_printer_online();
    if (state.execution_mode == CPC::ExecutionMode::Paused) {
        state.debugger = create_debugger_snapshot(debugger_disassembly_address,
                                                  debugger_disassembly_line_count,
                                                  debugger_stack_address,
                                                  debugger_stack_line_count,
                                                  debugger_hexdump_address,
                                                  debugger_hexdump_line_count,
                                                  debugger_disc_view);
    }
    return state;
}

void AnyCPC::navigate_debugger(DebuggerNavigation navigation, word address) {
    if (get_execution_mode() != CPC::ExecutionMode::Paused) {
        return;
    }

    switch (navigation) {
        case DebuggerNavigation::FollowPC:
            debugger_disassembly_address = reg_PC;
            break;

        case DebuggerNavigation::PreviousInstruction:
            debugger_disassembly_address = previous_disassembly_address(debugger_disassembly_address);
            break;

        case DebuggerNavigation::NextInstruction:
            debugger_disassembly_address = next_disassembly_address(debugger_disassembly_address);
            break;

        case DebuggerNavigation::PreviousPage:
            for (int i = 0; i < debugger_disassembly_line_count; ++i) {
                debugger_disassembly_address = previous_disassembly_address(debugger_disassembly_address);
            }
            break;

        case DebuggerNavigation::NextPage:
            for (int i = 0; i < debugger_disassembly_line_count; ++i) {
                debugger_disassembly_address = next_disassembly_address(debugger_disassembly_address);
            }
            break;

        case DebuggerNavigation::GotoAddress:
            debugger_disassembly_address = address;
            break;
    }

    publish_ui_state();
}

void AnyCPC::set_debugger_disassembly_line_count(int line_count) {
    const int new_line_count = std::max(1, std::min(line_count, 128));
    if (debugger_disassembly_line_count == new_line_count) {
        return;
    }

    debugger_disassembly_line_count = new_line_count;
    if (get_execution_mode() == CPC::ExecutionMode::Paused) {
        publish_ui_state();
    }
}

void AnyCPC::set_debugger_stack_address(word address) {
    if (debugger_stack_address == address) {
        return;
    }

    debugger_stack_address = address;
    if (get_execution_mode() == CPC::ExecutionMode::Paused) {
        publish_ui_state();
    }
}

void AnyCPC::set_debugger_stack_line_count(int line_count) {
    const int new_line_count = std::max(1, std::min(line_count, 128));
    if (debugger_stack_line_count == new_line_count) {
        return;
    }

    debugger_stack_line_count = new_line_count;
    if (get_execution_mode() == CPC::ExecutionMode::Paused) {
        publish_ui_state();
    }
}

void AnyCPC::set_debugger_hexdump_address(word address) {
    address &= 0xfff0;
    if (debugger_hexdump_address == address) {
        return;
    }

    debugger_hexdump_address = address;
    if (get_execution_mode() == CPC::ExecutionMode::Paused) {
        publish_ui_state();
    }
}

void AnyCPC::set_debugger_hexdump_line_count(int line_count) {
    const int new_line_count = std::max(1, std::min(line_count, 128));
    if (debugger_hexdump_line_count == new_line_count) {
        return;
    }

    debugger_hexdump_line_count = new_line_count;
    if (get_execution_mode() == CPC::ExecutionMode::Paused) {
        publish_ui_state();
    }
}

void AnyCPC::set_debugger_disc_view(DebuggerDiscViewState state) {
    state.drive = std::clamp(state.drive, 0, 1);
    state.side = std::max(0, state.side);
    state.track = std::max(0, state.track);
    state.first_line = std::max(0, state.first_line);
    state.line_count = std::clamp(state.line_count, 1, 256);
    debugger_disc_view = state;
    if (get_execution_mode() == CPC::ExecutionMode::Paused) {
        publish_ui_state();
    }
}

void AnyCPC::request_msgbox(MessageBoxIcon icon, const std::string& title, const std::string& message) {
    if (msgbox_callback) msgbox_callback({icon, title, message});
}

void AnyCPC::publish_ui_state() {
    if (ui_state_callback) ui_state_callback(create_ui_state());
    publish_runtime_status();
}

void AnyCPC::delete_wave_stream() {
    if (alc_sound_buffers) {
        wave_event_source.store(0, std::memory_order_relaxed);
        alSourceStop(alc_sound_source);
        alDeleteSources(1, &alc_sound_source);
        alDeleteBuffers(num_wave_buffers, alc_sound_buffers);
        delete[] alc_sound_buffers;
        alc_sound_buffers = 0;
        alc_sound_source = 0;
    }
}

void AnyCPC::delete_wave_buffer() {
    delete_wave_stream();

    if (wave_buffer) {
        delete[] wave_buffer;
        wave_buffer = 0;
    }
}

void AnyCPC::create_wave_buffer() {
    // Recreate only the OpenAL stream. The PSG working buffer and its chip
    // state survive speed changes.
    delete_wave_stream();

    // alloc and create sound buffers
    alc_sound_buffers = new ALuint[num_wave_buffers];
    alGenBuffers(num_wave_buffers, alc_sound_buffers);
    alGenSources(1, &alc_sound_source);
    wave_event_source.store(alc_sound_source, std::memory_order_relaxed);

    // Allocate and bind the PSG working buffer only once.
    if (!wave_buffer) {
        alc_wave_buffer_sz = (frequency / 50) * channels * 8;
        wave_buffer = new byte[alc_wave_buffer_sz];
        PSG8912::init();
    }

    // determine format and fill with zero
    if (bits == 8) {
        if (channels == 1) {
            alc_format = AL_FORMAT_MONO8;
        } else {
            alc_format = AL_FORMAT_STEREO8;
        }
    } else {
        if (channels == 1) {
            alc_format = AL_FORMAT_MONO16;
        } else {
            alc_format = AL_FORMAT_STEREO16;
        }
    }

    // setup stream
    for (int i = 0; i < num_wave_buffers; i++) {
        alBufferData(alc_sound_buffers[i], alc_format, wave_buffer, 0, frequency);
    }

    // Queue buffers
    alSourceQueueBuffers(alc_sound_source, num_wave_buffers, alc_sound_buffers);
    alSourcePlay(alc_sound_source);
}

void AnyCPC::destroy_object() {
    // delete sounds
    size_t sz = sound_datas.size();
    for (size_t i = 0; i < sz; i++) {
        alDeleteSources(1, &sound_datas[i].sound_source);
        alDeleteBuffers(1, &sound_datas[i].sound_buffer);
    }

    // destroy OpenAL
    if (set_wave_event_callback) set_wave_event_callback(nullptr, nullptr);
    delete_wave_buffer();
    if (alc_context) {
        if (alcGetCurrentContext() == alc_context) alcMakeContextCurrent(nullptr);
        alcDestroyContext(alc_context);
    }
    if (alc_device) alcCloseDevice(alc_device);

    // destroy SDL
    close_joysticks();
    SDL_QuitSubSystem(SDL_INIT_GAMECONTROLLER);
}

namespace {

bool allowed_during_remote_control(EmulationCommand command) {
    switch (command) {
    case EmulationCommand::GdbAttach:
    case EmulationCommand::GdbRequest:
    case EmulationCommand::GdbDisconnect:
    case EmulationCommand::Shutdown:
    case EmulationCommand::Pause:
    case EmulationCommand::ReleaseAllKeys:
    case EmulationCommand::RefreshDisplay:
    case EmulationCommand::DebuggerNavigate:
    case EmulationCommand::DebuggerSaveBreakpoints:
    case EmulationCommand::DebuggerSetDisassemblySettings:
    case EmulationCommand::DebuggerFindInstruction:
    case EmulationCommand::DebuggerSetDisassemblyLineCount:
    case EmulationCommand::DebuggerSetStackAddress:
    case EmulationCommand::DebuggerSetStackLineCount:
    case EmulationCommand::DebuggerSetHexdumpAddress:
    case EmulationCommand::DebuggerSetHexdumpLineCount:
    case EmulationCommand::DebuggerFindMemory:
    case EmulationCommand::DebuggerSaveMemory:
    case EmulationCommand::DebuggerSetMemoryView:
    case EmulationCommand::DebuggerSetDiscView:
    case EmulationCommand::SaveSnapshot:
    case EmulationCommand::SaveScreenshot:
    case EmulationCommand::SaveRawScreenshot:
    case EmulationCommand::SetMonitorType:
    case EmulationCommand::SetMonitorSettings:
    case EmulationCommand::SetEmulationSpeed:
        return true;
    default:
        return false;
    }
}

} // namespace

void AnyCPC::process_command(const EmulationMessage& msg) {
    if (gdb_controller && !allowed_during_remote_control(msg.command)) return;
    switch (msg.command) {
        case EmulationCommand::GdbAttach: {
            const auto& link = static_cast<const CommandParameterGdbConnection&>(*msg.parameter).connection;
            if (gdb_controller || !link->open.load()) break;
            gdb_controller.emplace(*this, link);
            const bool already_paused = get_execution_mode() == CPC::ExecutionMode::Paused;
            gdb_controller->attach();
            if (already_paused) publish_ui_state();
            break;
        }

        case EmulationCommand::GdbRequest: {
            const auto& parameter = static_cast<const CommandParameterGdbRequest&>(*msg.parameter);
            if (!gdb_controller || !gdb_controller->is(parameter.connection) || !parameter.connection->open.load()) break;
            if (parameter.request.operation == GdbRsp::Operation::Detach) {
                gdb_controller->detach();
                gdb_controller.reset();
                publish_ui_state();
                parameter.connection->reply(GdbRsp::Result{});
            } else if (gdb_controller->request(parameter.request)) {
                if (parameter.request.operation == GdbRsp::Operation::Breakpoint) publish_ui_state();
                else state_changed();
            }
            break;
        }

        case EmulationCommand::GdbDisconnect: {
            const auto& link = static_cast<const CommandParameterGdbConnection&>(*msg.parameter).connection;
            if (!gdb_controller || !gdb_controller->is(link)) break;
            gdb_controller->detach();
            gdb_controller.reset();
            publish_ui_state();
            break;
        }
        case EmulationCommand::ReleaseAllKeys: {
            reset_matrix();
            break;
        }

        case EmulationCommand::RefreshDisplay: {
            publish_display(get_execution_mode() == CPC::ExecutionMode::Paused
                                ? RenderModeDebugger : RenderModeFrame, false);
            break;
        }

        case EmulationCommand::Shutdown: {
            if (gdb_controller) {
                gdb_controller->detach();
                gdb_controller.reset();
            }
            if (!pending_screenshots.empty()) {
                publish_display(get_execution_mode() == CPC::ExecutionMode::Paused
                                    ? RenderModeDebugger : RenderModeFrame, false);
            }
            quit();
            break;
        }

        case EmulationCommand::Run: {
            resume();
            break;
        }

        case EmulationCommand::Pause: {
            pause();
            break;
        }

        case EmulationCommand::StepInto: {
            step_into();
            break;
        }

        case EmulationCommand::StepOver: {
            step_over();
            break;
        }

        case EmulationCommand::StepOut: {
            step_out();
            break;
        }

        case EmulationCommand::DebuggerNavigate: {
            const CommandParameterDebuggerNavigate& parameter =
                static_cast<const CommandParameterDebuggerNavigate&>(*msg.parameter);
            navigate_debugger(parameter.navigation, parameter.address);
            break;
        }

        case EmulationCommand::DebuggerToggleBreakpoint: {
            if (get_execution_mode() == CPC::ExecutionMode::Paused) {
                const CommandParameterDebuggerBreakpoint& parameter =
                    static_cast<const CommandParameterDebuggerBreakpoint&>(*msg.parameter);
                toggle_breakpoint(parameter.address);
                publish_ui_state();
            }
            break;
        }

        case EmulationCommand::DebuggerClearBreakpoints: {
            if (get_execution_mode() == CPC::ExecutionMode::Paused) {
                Memory::clear_breakpoints();
                publish_ui_state();
            }
            break;
        }

        case EmulationCommand::DebuggerSaveBreakpoints: {
            if (get_execution_mode() != CPC::ExecutionMode::Paused) break;
            const auto& parameter =
                static_cast<const CommandParameterDebuggerBreakpointFile&>(
                    *msg.parameter);
            try {
                save_breakpoint_file(parameter.filename, debug_metadata());
            } catch (const std::exception& e) {
                request_msgbox(MessageBoxIcon::Critical,
                               "Cannot save breakpoints", e.what());
            } catch (...) {
                request_msgbox(MessageBoxIcon::Critical,
                               "Cannot save breakpoints",
                               "Unknown error while saving breakpoints.");
            }
            break;
        }

        case EmulationCommand::DebuggerLoadBreakpoints: {
            if (get_execution_mode() != CPC::ExecutionMode::Paused) break;
            const auto& parameter =
                static_cast<const CommandParameterDebuggerBreakpointFile&>(
                    *msg.parameter);
            try {
                set_debug_metadata(load_breakpoint_file(parameter.filename));
                publish_ui_state();
            } catch (const std::exception& e) {
                request_msgbox(MessageBoxIcon::Critical,
                               "Cannot load breakpoints", e.what());
            } catch (...) {
                request_msgbox(MessageBoxIcon::Critical,
                               "Cannot load breakpoints",
                               "Unknown error while loading breakpoints.");
            }
            break;
        }

        case EmulationCommand::DebuggerSetZ80Register: {
            if (get_execution_mode() != CPC::ExecutionMode::Paused) break;

            const auto& parameter =
                static_cast<const CommandParameterDebuggerZ80Register&>(*msg.parameter);
            if (debug_write_register(parameter.reg, parameter.value) == CpcDebug::Error::None) {
                if (parameter.reg == CpcDebug::Register::SP &&
                    !stack_contains_address(debugger_stack_address, reg_SP, debugger_stack_line_count)) {
                    debugger_stack_address = reg_SP;
                }
                if (parameter.reg == CpcDebug::Register::PC &&
                    !disassembly_contains_address(debugger_disassembly_address, reg_PC, debugger_disassembly_line_count)) {
                    debugger_disassembly_address = reg_PC;
                }
            }
            publish_ui_state();
            break;
        }

        case EmulationCommand::DebuggerSetCRTCRegister: {
            if (get_execution_mode() != CPC::ExecutionMode::Paused) break;

            const auto& parameter =
                static_cast<const CommandParameterDebuggerPeripheralRegister&>(*msg.parameter);
            CRTC::write_register(parameter.reg, parameter.value);
            publish_ui_state();
            break;
        }

        case EmulationCommand::DebuggerSetPSGRegister: {
            if (get_execution_mode() != CPC::ExecutionMode::Paused) break;

            const auto& parameter =
                static_cast<const CommandParameterDebuggerPeripheralRegister&>(*msg.parameter);
            if (parameter.reg < 16) {
                PSG8912::ay_write_reg(parameter.reg, parameter.value);
                publish_ui_state();
            }
            break;
        }

        case EmulationCommand::DebuggerSetPPIRegister: {
            if (get_execution_mode() != CPC::ExecutionMode::Paused) break;

            const auto& parameter =
                static_cast<const CommandParameterDebuggerPeripheralRegister&>(*msg.parameter);
            if (parameter.reg < 4) {
                write_ppi_register(parameter.reg, parameter.value);
                publish_ui_state();
            }
            break;
        }

        case EmulationCommand::DebuggerSetGateArrayPalette: {
            if (get_execution_mode() != CPC::ExecutionMode::Paused) break;

            const auto& parameter =
                static_cast<const CommandParameterDebuggerGateArrayPalette&>(*msg.parameter);
            if (parameter.pen <= 16 && parameter.colour < 32) {
                GateArray::set_palette_colour(parameter.pen, parameter.colour);
                publish_ui_state();
            }
            break;
        }

        case EmulationCommand::DebuggerSetGateArrayMode: {
            if (get_execution_mode() != CPC::ExecutionMode::Paused) break;

            const auto& parameter =
                static_cast<const CommandParameterDebuggerGateArrayMode&>(*msg.parameter);
            if (parameter.mode <= 3) {
                GateArray::set_screen_mode(parameter.mode);
                publish_ui_state();
            }
            break;
        }

        case EmulationCommand::DebuggerSetRomDisabled: {
            if (get_execution_mode() != CPC::ExecutionMode::Paused) break;

            const auto& parameter =
                static_cast<const CommandParameterDebuggerRomDisabled&>(*msg.parameter);
            set_rom_disabled(parameter.rom == DebuggerRom::Lower,
                             parameter.disabled);
            publish_ui_state();
            break;
        }

        case EmulationCommand::DebuggerSetTapeMotor: {
            if (get_execution_mode() != CPC::ExecutionMode::Paused) break;

            const auto& parameter =
                static_cast<const CommandParameterDebuggerTapeMotor&>(*msg.parameter);
            set_tape_motor(parameter.on);
            publish_ui_state();
            break;
        }

        case EmulationCommand::DebuggerSetTapeBlock: {
            if (get_execution_mode() != CPC::ExecutionMode::Paused) break;

            const auto& parameter =
                static_cast<const CommandParameterDebuggerTapeBlock&>(*msg.parameter);
            set_tape_block(parameter.block);
            publish_ui_state();
            break;
        }

        case EmulationCommand::DebuggerSetFDCMotor: {
            if (get_execution_mode() != CPC::ExecutionMode::Paused) break;

            const auto& parameter =
                static_cast<const CommandParameterDebuggerFDCMotor&>(*msg.parameter);
            set_fdc_motor(parameter.on);
            publish_ui_state();
            break;
        }

        case EmulationCommand::DebuggerSetDisassemblySettings: {
            const CommandParameterDebuggerDisassemblySettings& parameter =
                static_cast<const CommandParameterDebuggerDisassemblySettings&>(
                    *msg.parameter);
            set_disassembly_settings(parameter.settings);
            if (get_execution_mode() == CPC::ExecutionMode::Paused) {
                publish_ui_state();
            }
            break;
        }

        case EmulationCommand::DebuggerAssembleInstruction: {
            if (get_execution_mode() != CPC::ExecutionMode::Paused) break;
            const auto& parameter =
                static_cast<const CommandParameterDebuggerInstruction&>(
                    *msg.parameter);
            std::string error;
            const auto bytes = assemble_instruction(
                parameter.address, parameter.instruction, error);
            DebuggerInstructionResult result;
            result.operation = DebuggerInstructionOperation::Assemble;
            result.address = parameter.address;
            if (bytes) {
                for (size_t offset = 0; offset < bytes->size(); ++offset) {
                    write_debug_byte(static_cast<word>(parameter.address + offset),
                                     (*bytes)[offset]);
                }
                result.success = true;
                result.next_address = static_cast<word>(
                    parameter.address + bytes->size());
            } else {
                result.message = std::move(error);
            }
            debugger_instruction_result = std::move(result);
            publish_ui_state();
            debugger_instruction_result.reset();
            break;
        }

        case EmulationCommand::DebuggerFindInstruction: {
            if (get_execution_mode() != CPC::ExecutionMode::Paused) break;
            const auto& parameter =
                static_cast<const CommandParameterDebuggerInstruction&>(
                    *msg.parameter);
            std::string error;
            const auto bytes = assemble_instruction(
                parameter.address, parameter.instruction, error);
            DebuggerInstructionResult result;
            result.operation = DebuggerInstructionOperation::Find;
            result.address = parameter.address;
            if (!bytes) {
                result.message = std::move(error);
            } else if (const auto found = find_debug_bytes(
                           *bytes, parameter.address)) {
                result.success = true;
                result.address = *found;
                result.next_address = static_cast<word>(
                    *found + bytes->size());
                debugger_disassembly_address = *found;
            } else {
                result.message = "Instruction not found.";
            }
            debugger_instruction_result = std::move(result);
            publish_ui_state();
            debugger_instruction_result.reset();
            break;
        }

        case EmulationCommand::DebuggerSetDisassemblyLineCount: {
            const CommandParameterDebuggerLineCount& parameter =
                static_cast<const CommandParameterDebuggerLineCount&>(*msg.parameter);
            set_debugger_disassembly_line_count(parameter.line_count);
            break;
        }

        case EmulationCommand::DebuggerSetStackAddress: {
            const CommandParameterDebuggerStackAddress& parameter =
                static_cast<const CommandParameterDebuggerStackAddress&>(*msg.parameter);
            set_debugger_stack_address(parameter.address);
            break;
        }

        case EmulationCommand::DebuggerSetStackLineCount: {
            const CommandParameterDebuggerStackLineCount& parameter =
                static_cast<const CommandParameterDebuggerStackLineCount&>(*msg.parameter);
            set_debugger_stack_line_count(parameter.line_count);
            break;
        }

        case EmulationCommand::DebuggerSetHexdumpAddress: {
            const CommandParameterDebuggerHexdumpAddress& parameter =
                static_cast<const CommandParameterDebuggerHexdumpAddress&>(*msg.parameter);
            set_debugger_hexdump_address(parameter.address);
            break;
        }

        case EmulationCommand::DebuggerSetHexdumpLineCount: {
            const CommandParameterDebuggerHexdumpLineCount& parameter =
                static_cast<const CommandParameterDebuggerHexdumpLineCount&>(*msg.parameter);
            set_debugger_hexdump_line_count(parameter.line_count);
            break;
        }

        case EmulationCommand::DebuggerWriteMemoryByte: {
            if (get_execution_mode() != CPC::ExecutionMode::Paused) break;

            const auto& parameter =
                static_cast<const CommandParameterDebuggerMemoryByte&>(*msg.parameter);
            write_debug_byte(parameter.address, parameter.value);
            render(RenderModeDebugger);
            publish_ui_state();
            break;
        }

        case EmulationCommand::DebuggerWriteDiscByte: {
            if (get_execution_mode() != CPC::ExecutionMode::Paused) break;

            const auto& parameter =
                static_cast<const CommandParameterDebuggerDiscByte&>(*msg.parameter);
            DSK *disk = FDC::get_disk(parameter.drive);
            if (disk && disk->write_track_byte(
                    parameter.track, parameter.side,
                    parameter.offset, parameter.value)) {
                publish_ui_state();
            }
            break;
        }

        case EmulationCommand::DebuggerFindMemory: {
            if (get_execution_mode() != CPC::ExecutionMode::Paused) break;
            const auto& parameter =
                static_cast<const CommandParameterDebuggerFindMemory&>(
                    *msg.parameter);
            const std::optional<word> found = find_debug_bytes(
                parameter.pattern, parameter.after_address);
            if (found) {
                debugger_hexdump_address = *found;
                publish_ui_state();
            } else {
                request_msgbox(MessageBoxIcon::Information,
                               "Find in memory", "Pattern not found.");
            }
            break;
        }

        case EmulationCommand::DebuggerSaveMemory: {
            if (get_execution_mode() != CPC::ExecutionMode::Paused) break;
            const auto& parameter =
                static_cast<const CommandParameterDebuggerSaveMemory&>(
                    *msg.parameter);
            try {
                const std::vector<byte> data =
                    read_debug_bytes(parameter.from, parameter.to);
                std::ofstream output(parameter.filename,
                                     std::ios::binary | std::ios::trunc);
                if (!output) {
                    throw Exception("Cannot open binary file for writing.");
                }
                output.write(reinterpret_cast<const char *>(data.data()),
                             static_cast<std::streamsize>(data.size()));
                if (!output) {
                    throw Exception("Cannot write binary file.");
                }
            } catch (const std::exception& e) {
                request_msgbox(MessageBoxIcon::Critical,
                               "Cannot save binary file", e.what());
            } catch (...) {
                request_msgbox(MessageBoxIcon::Critical,
                               "Cannot save binary file",
                               "Unknown error while saving memory.");
            }
            break;
        }

        case EmulationCommand::DebuggerLoadMemory: {
            if (get_execution_mode() != CPC::ExecutionMode::Paused) break;
            const auto& parameter =
                static_cast<const CommandParameterDebuggerLoadMemory&>(
                    *msg.parameter);
            try {
                write_debug_bytes(parameter.address, parameter.data);
                clear_walkpoints();
                render(RenderModeDebugger);
                publish_ui_state();
            } catch (const std::exception& e) {
                request_msgbox(MessageBoxIcon::Critical,
                               "Cannot load binary file", e.what());
            } catch (...) {
                request_msgbox(MessageBoxIcon::Critical,
                               "Cannot load binary file",
                               "Unknown error while loading memory.");
            }
            break;
        }

        case EmulationCommand::DebuggerSetMemoryView: {
            if (get_execution_mode() == CPC::ExecutionMode::Paused) {
                const CommandParameterDebuggerMemoryView& parameter =
                    static_cast<const CommandParameterDebuggerMemoryView&>(*msg.parameter);
                set_memory_view_state(parameter.state);
                publish_ui_state();
            }
            break;
        }

        case EmulationCommand::DebuggerSetDiscView: {
            if (get_execution_mode() == CPC::ExecutionMode::Paused) {
                const CommandParameterDebuggerDiscView& parameter =
                    static_cast<const CommandParameterDebuggerDiscView&>(*msg.parameter);
                set_debugger_disc_view(parameter.state);
            }
            break;
        }

        case EmulationCommand::Reset: {
            const auto& parameter = static_cast<const CommandParameterReset&>(*msg.parameter);
            if (parameter.configuration && !try_apply_machine_configuration(*parameter.configuration)) {
                if (machine_configuration_callback) {
                    machine_configuration_callback(false, machine_configuration, false);
                }
                break;
            }
            set_crtc_type(parameter.crtc_type);
            ++phosphor_generation;
            reset();
            if (parameter.configuration) {
                if (machine_configuration_callback) {
                    machine_configuration_callback(true, machine_configuration, false);
                }
                if (get_execution_mode() != CPC::ExecutionMode::Paused) publish_ui_state();
            }
            break;
        }

        case EmulationCommand::LoadSnapshot: {
            const auto& parameter = static_cast<const CommandParameterLoadSnapshot&>(
                *msg.parameter);
            ++phosphor_generation;
            try {
                load_snapshot(parameter.data);
                debugger_disassembly_address = reg_PC;
                debugger_stack_address = reg_SP;
                clear_walkpoints();
                if (get_execution_mode() == CPC::ExecutionMode::Paused) {
                    render(RenderModeDebugger);
                }
                publish_ui_state();
            } catch (const std::exception& e) {
                request_msgbox(MessageBoxIcon::Critical,
                               "Cannot load snapshot", e.what());
            } catch (...) {
                request_msgbox(MessageBoxIcon::Critical,
                               "Cannot load snapshot",
                               "Unknown error while loading snapshot.");
            }
            break;
        }

        case EmulationCommand::SaveSnapshot: {
            const auto& parameter = static_cast<const CommandParameterSaveSnapshot&>(
                *msg.parameter);
            try {
                const std::vector<byte> snapshot =
                    save_snapshot(parameter.memory_kb);
                std::ofstream output(parameter.filename,
                                     std::ios::binary | std::ios::trunc);
                if (!output) {
                    throw Exception("Cannot open snapshot file for writing.");
                }
                output.write(reinterpret_cast<const char *>(snapshot.data()),
                             static_cast<std::streamsize>(snapshot.size()));
                if (!output) {
                    throw Exception("Cannot write snapshot file.");
                }
            } catch (const std::exception& e) {
                request_msgbox(MessageBoxIcon::Critical,
                               "Cannot save snapshot", e.what());
            } catch (...) {
                request_msgbox(MessageBoxIcon::Critical,
                               "Cannot save snapshot",
                               "Unknown error while saving snapshot.");
            }
            break;
        }

        case EmulationCommand::SaveScreenshot:
        case EmulationCommand::SaveRawScreenshot: {
            const auto& parameter =
                static_cast<const CommandParameterSaveScreenshot&>(*msg.parameter);
            pending_screenshots.push_back({
                parameter.filename,
                msg.command == EmulationCommand::SaveRawScreenshot
            });
            if (get_execution_mode() == CPC::ExecutionMode::Paused) {
                render(RenderModeDebugger);
            }
            break;
        }

        case EmulationCommand::OpenPrinterFile: {
            const auto& parameter =
                static_cast<const CommandParameterOpenPrinterFile&>(*msg.parameter);
            try {
                open_printer_file(parameter.filename.c_str(), parameter.append);
                set_printer_online(true);
            } catch (const std::exception& e) {
                set_printer_online(false);
                request_msgbox(MessageBoxIcon::Critical,
                               "Cannot open printer output file", e.what());
            } catch (...) {
                set_printer_online(false);
                request_msgbox(MessageBoxIcon::Critical,
                               "Cannot open printer output file",
                               "Unknown error while opening printer output file.");
            }
            publish_ui_state();
            break;
        }

        case EmulationCommand::FlushPrinterFile: {
            try {
                flush_printer_file();
            } catch (const std::exception& e) {
                request_msgbox(MessageBoxIcon::Critical,
                               "Cannot flush printer output file", e.what());
            } catch (...) {
                request_msgbox(MessageBoxIcon::Critical,
                               "Cannot flush printer output file",
                               "Unknown error while flushing printer output file.");
            }
            publish_ui_state();
            break;
        }

        case EmulationCommand::ClosePrinterFile: {
            close_printer_file();
            set_printer_online(false);
            publish_ui_state();
            break;
        }

        case EmulationCommand::SetPrinterOnline: {
            const bool online =
                static_cast<const CommandParameterPrinterOnline&>(
                    *msg.parameter).online;
            set_printer_online(is_printer_file_open() && online);
            publish_ui_state();
            break;
        }

        case EmulationCommand::SetDigiBlaster:
            set_digiblaster(static_cast<const CommandParameterDigiBlaster&>(*msg.parameter).enabled);
            break;

        case EmulationCommand::LoadBinary: {
            const auto& parameter = static_cast<const CommandParameterLoadBinary&>(
                *msg.parameter);
            try {
                load_binary(parameter.data, parameter.address);
                clear_walkpoints();
                if (get_execution_mode() == CPC::ExecutionMode::Paused) {
                    render(RenderModeDebugger);
                }
                publish_ui_state();
            } catch (const std::exception& e) {
                request_msgbox(MessageBoxIcon::Critical,
                               "Cannot load binary", e.what());
            } catch (...) {
                request_msgbox(MessageBoxIcon::Critical,
                               "Cannot load binary",
                               "Unknown error while loading binary file.");
            }
            break;
        }

        case EmulationCommand::InsertDisk: {
            const CommandParameterInsertDisk& prm = static_cast<const CommandParameterInsertDisk&>(*msg.parameter);
            bool inserted = false;
            try {
                eject_disk(prm.drive);
                if (prm.memory_image) {
                    const std::string display_name =
                        prm.source.filename + "/" + prm.source.archive_member;
                    MemoryReader reader(display_name.c_str(), prm.data.data(), prm.data.size());
                    insert_disk(prm.drive, new DSK(reader, true));
                } else {
                    insert_disk(prm.drive,
                                new DSK(FileReader(prm.source.filename.c_str()),
                                        prm.write_protected));
                }
                inserted = true;
            } catch (const std::exception& e) {
                request_msgbox(MessageBoxIcon::Critical, "Cannot insert disc", e.what());
            } catch (...) {
                request_msgbox(MessageBoxIcon::Critical, "Cannot insert disc", "Unknown error while reading disc image.");
            }
            disk_changed_callback(prm.drive, inserted,
                                  inserted ? prm.source : MediaSource{});
            publish_ui_state();
            break;
        }

        case EmulationCommand::InsertBlankDisk: {
            const CommandParameterInsertBlankDisk& prm =
                static_cast<const CommandParameterInsertBlankDisk&>(*msg.parameter);
            bool inserted = false;
            try {
                eject_disk(prm.drive);

                byte sides = 1;
                byte tracks = 40;

                switch (prm.geometry) {
                    case BlankDiskGeometry::SingleSided40Tracks:
                        sides = 1;
                        tracks = 40;
                        break;
                    case BlankDiskGeometry::DoubleSided40Tracks:
                        sides = 2;
                        tracks = 40;
                        break;
                    case BlankDiskGeometry::SingleSided80Tracks:
                        sides = 1;
                        tracks = 80;
                        break;
                    case BlankDiskGeometry::DoubleSided80Tracks:
                        sides = 2;
                        tracks = 80;
                        break;
                }

                DSK::geometry_t geometry{};
                geometry.num_sectors = 9;
                geometry.num_sides = sides;
                geometry.num_tracks = tracks;

                if (prm.format_disk) {
                    geometry.filler_byte = 0xe5;
                    if (tracks == 40) {
                        geometry.gap3 = 78;
                        const byte sector_ids[9] = {
                            0xc1, 0xc6, 0xc2, 0xc7, 0xc3,
                            0xc8, 0xc4, 0xc9, 0xc5
                        };
                        std::copy(sector_ids, sector_ids + 9, geometry.R);
                    } else {
                        geometry.gap3 = 42;
                        const byte sector_ids[9] = {
                            0x01, 0x02, 0x03, 0x04, 0x05,
                            0x06, 0x07, 0x08, 0x09
                        };
                        std::copy(sector_ids, sector_ids + 9, geometry.R);
                    }
                } else {
                    geometry.gap3 = tracks == 40 ? 78 : 42;
                    geometry.filler_byte = 0x00;
                }

                auto disk = std::make_unique<DSK>(prm.filename.c_str(), &geometry);

                // Create the image on disk immediately. Further FDC writes set the
                // modified flag again and are saved on eject/shutdown.
                disk->save();
                insert_disk(prm.drive, disk.release());
                inserted = true;
            } catch (const std::exception& e) {
                request_msgbox(MessageBoxIcon::Critical,
                               "Cannot create blank disc", e.what());
            } catch (...) {
                request_msgbox(MessageBoxIcon::Critical,
                               "Cannot create blank disc",
                               "Unknown error while creating disc image.");
            }

            const MediaSource source{prm.filename, {}};
            disk_changed_callback(prm.drive, inserted,
                                  inserted ? source : MediaSource{});
            publish_ui_state();
            break;
        }

        case EmulationCommand::EjectDisk: {
            const int drive =
                static_cast<const CommandParameterEjectDisk&>(*msg.parameter).drive;
            try {
                eject_disk(drive);
                disk_changed_callback(drive, false, {});
            } catch (const std::exception& e) {
                request_msgbox(MessageBoxIcon::Critical, "Cannot eject disc", e.what());
            } catch (...) {
                request_msgbox(MessageBoxIcon::Critical, "Cannot eject disc",
                               "Unknown error while saving disc image.");
            }
            publish_ui_state();
            break;
        }

        case EmulationCommand::SetDiskWriteProtected: {
            const CommandParameterDiskWriteProtected& prm =
                static_cast<const CommandParameterDiskWriteProtected&>(*msg.parameter);
            DSK *disk = get_disk(prm.drive);
            if (disk) {
                disk->set_write_protected(prm.write_protected);
            }
            publish_ui_state();
            break;
        }

        case EmulationCommand::InsertTape: {
            const CommandParameterInsertTape& prm = static_cast<const CommandParameterInsertTape&>(*msg.parameter);
            bool inserted = false;
            try {
                eject_tape();
                if (prm.memory_image) {
                    const std::string display_name =
                        prm.source.filename + "/" + prm.source.archive_member;
                    MemoryReader reader(display_name.c_str(), prm.data.data(), prm.data.size());
                    insert_tape(reader);
                } else {
                    insert_tape(FileReader(prm.source.filename.c_str()));
                }
                inserted = true;
            } catch (const std::exception& e) {
                request_msgbox(MessageBoxIcon::Critical, "Cannot insert tape", e.what());
            } catch (...) {
                request_msgbox(MessageBoxIcon::Critical, "Cannot insert tape", "Unknown error while reading tape image.");
            }

            tape_changed_callback(inserted, inserted ? prm.source : MediaSource{});
            publish_ui_state();
            break;
        }

        case EmulationCommand::EjectTape: {
            eject_tape();
            tape_changed_callback(false, {});
            publish_ui_state();
            break;
        }

        case EmulationCommand::RewindTape: {
            rewind_tape();
            publish_ui_state();
            break;
        }

        case EmulationCommand::PlayTape: {
            start_tape();
            publish_ui_state();
            break;
        }

        case EmulationCommand::StopTape: {
            stop_tape();
            publish_ui_state();
            break;
        }

        case EmulationCommand::StartAutotype: {
            const CommandParameterAutotype& parameter =
                static_cast<const CommandParameterAutotype&>(*msg.parameter);
            if (!parameter.text.empty()) {
                release_joystick_port(0);
                release_joystick_port(1);
                start_autotype(parameter.text.c_str());
            }
            break;
        }

        case EmulationCommand::StopAutotype: {
            stop_autotype();
            break;
        }

        case EmulationCommand::SetKeyboardConfiguration: {
            keyboard_configuration =
                static_cast<const CommandParameterKeyboardConfiguration&>(
                    *msg.parameter).configuration;
            set_keyboard_type(keyboard_configuration.layout == KeyboardLayout::Azerty
                                  ? Keyboard::TypeAZERTY
                                  : Keyboard::TypeQWERTY);
            init_keyboard();
            reset_matrix();
            break;
        }

        case EmulationCommand::SetJoystickConfigurations: {
            release_joystick_port(0);
            release_joystick_port(1);
            joystick_configurations =
                static_cast<const CommandParameterJoystickConfigurations&>(
                    *msg.parameter).configurations;
            for (JoystickConfiguration& configuration : joystick_configurations) {
                configuration.device_occurrence = std::max(0, configuration.device_occurrence);
                configuration.horizontal_axis = std::max(0, configuration.horizontal_axis);
                configuration.vertical_axis = std::max(0, configuration.vertical_axis);
                configuration.dead_zone_horizontal = std::clamp(
                    configuration.dead_zone_horizontal, 0, 32767);
                configuration.dead_zone_vertical = std::clamp(
                    configuration.dead_zone_vertical, 0, 32767);
                configuration.fire_1_button = std::max(-1, configuration.fire_1_button);
                configuration.fire_2_button = std::max(-1, configuration.fire_2_button);
            }
            publish_joystick_state();
            break;
        }

        case EmulationCommand::RefreshJoysticks: {
            release_joystick_port(0);
            release_joystick_port(1);
            grab_joysticks();
            break;
        }

        case EmulationCommand::PollJoysticks: {
            SDL_JoystickUpdate();
            publish_joystick_state();
            break;
        }

        case EmulationCommand::SetMachineConfiguration: {
            const auto& parameter = static_cast<const CommandParameterMachineConfiguration&>(*msg.parameter);
            const bool applied = try_apply_machine_configuration(parameter.configuration);
            if (machine_configuration_callback) {
                machine_configuration_callback(applied, machine_configuration, parameter.user_edit);
            }
            if (applied) publish_ui_state();
            break;
        }

        case EmulationCommand::SetComputerBrand: {
            const ComputerBrand brand =
                static_cast<const CommandParameterComputerBrand&>(*msg.parameter).brand;
            set_cpc_brand(static_cast<GateArray::Brand>(brand));
            publish_ui_state();
            break;
        }


        case EmulationCommand::SetMonitorType: {
            set_monitor_type(static_cast<const CommandParameterMonitorType&>(*msg.parameter).monitor_type);
            if (get_execution_mode() == CPC::ExecutionMode::Paused) {
                render(RenderModeDebugger);
            }
            publish_ui_state();
            break;
        }

        case EmulationCommand::SetMonitorSettings: {
            set_monitor_settings(
                static_cast<const CommandParameterMonitorSettings&>(*msg.parameter).settings);
            if (get_execution_mode() == CPC::ExecutionMode::Paused) {
                render(RenderModeDebugger);
            }
            publish_ui_state();
            break;
        }

        case EmulationCommand::SetEmulationSpeed: {
            set_emulation_speed(
                static_cast<const CommandParameterEmulationSpeed&>(
                    *msg.parameter).settings);
            publish_ui_state();
            break;
        }

        default:
            break;
    }
}
