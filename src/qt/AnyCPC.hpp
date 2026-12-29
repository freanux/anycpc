#ifndef ANYCPC_HPP
#define ANYCPC_HPP

#include "CPC.hpp"
#include "CpcFrameExchange.hpp"
#include "CpcInputQueue.hpp"
#include "Resources.hpp"
#include "EmulationCommands.hpp"
#include "EmulationRuntimeStatus.hpp"
#include "EmulationUiState.hpp"
#include "EmulationTypes.hpp"
#include "DebuggerInstructionResult.hpp"
#include "MessageBoxRequest.hpp"
#include "JoystickConfiguration.hpp"

#include <SDL2/SDL.h>

#include <al.h>
#include <alc.h>
#include <alext.h>

#include <atomic>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>
#include <functional>

class AnyCPCException : public Exception {
public:
    AnyCPCException(const char *msg) : Exception(msg) { }
    AnyCPCException(const std::string& msg) : Exception(msg) { }
};

class AnyCPC : public CPC {
public:
    using UiStateCallback = std::function<void(const EmulationUiState&)>;
    using MessageBoxCallback = std::function<void(const MessageBoxRequest&)>;
    using DiskChangedCallback =
        std::function<void(int, bool, const MediaSource&)>;
    using TapeChangedCallback =
        std::function<void(bool, const MediaSource&)>;
    using MachineConfigurationCallback =
        std::function<void(bool, const MachineConfiguration&, bool)>;
    using JoystickStateCallback = std::function<void(const JoystickSnapshot&)>;
    using RuntimeStatusCallback =
        std::function<void(const EmulationRuntimeStatus&)>;
    using FrameReadyCallback = std::function<void()>;

    AnyCPC(Resources& res, CpcInputQueue& input_queue,
          CpcFrameExchange& frame_exchange,
          EmulationCommandQueue& emulation_command_queue,
          FrameReadyCallback frame_ready_callback, UiStateCallback callback,
          MessageBoxCallback msgbox_callback, DiskChangedCallback disk_changed_callback,
          TapeChangedCallback tape_changed_callback,
          MachineConfigurationCallback machine_configuration_callback,
          JoystickStateCallback joystick_state_callback,
          RuntimeStatusCallback runtime_status_callback);
    virtual ~AnyCPC();

    void publish_ui_state();

    void set_monitor_type(MonitorType type);
    MonitorType get_monitor_type() const;
    void set_monitor_settings(const MonitorSettings& settings);
    void set_model_type(ModelType type);
    ModelType get_model_type() const;
    void set_scanline_intensity(float v);
    float get_scanline_intensity() const;
    void set_rgb_shift(float v);
    float get_rgb_shift() const;
    void set_monitor_snow(float v);
    float get_monitor_snow() const;
    void set_long_wave_distortion(float v);
    float get_long_wave_distortion() const;
    void set_short_wave_distortion(float v);
    float get_short_wave_distortion() const;
    void set_contrast(float v);
    float get_contrast() const;
    void set_brightness(float v);
    float get_brightness() const;
    void set_cornersize(float v);
    float get_cornersize() const;
    void set_cornersmooth(float v);
    float get_cornersmooth() const;
    void set_curvature(float v);
    float get_curvature() const;
    void set_emulation_speed(const EmulationSpeedSettings& settings);

protected:
    // CPC
    virtual void process_pending_commands(bool wait);
    virtual bool is_emulation_throttled() const;
    void wait_for_emulation_event() override;
    virtual void state_changed();

    // Interface
    virtual void render(RenderMode);
    void publish_display(RenderMode render_mode, bool completed_frame);
    virtual int load_sound(const DataReader& data, bool loop);
    virtual void play_sound(int identifier) throw ();
    virtual void stop_sound(int identifier) throw ();
    virtual void stop_all_sounds() throw ();
    virtual void set_sound_volume(int identifier, float value) throw ();
    virtual void set_sound_pitch(int identifier, float value) throw ();
    virtual void set_wave_volume(float v) throw ();
    virtual bool are_wave_buffers_processed() const throw ();
    virtual void requeue_wave_buffers(int buffer_size) throw ();

private:
    typedef std::map<std::uint32_t, byte> KeyMap;
    struct OpenJoystick {
        SDL_Joystick *handle = nullptr;
        SDL_JoystickID instance_id = -1;
        std::string guid;
        int occurrence = 0;
    };

    struct SoundData {
        SoundData() : sound_buffer(0), sound_source(0) { }

        ALuint sound_buffer;
        ALuint sound_source;
    };

    struct ScreenshotRequest {
        std::string filename;
        bool raw;
    };

    typedef std::vector<SoundData> SoundDatas;

    Resources& res;
    CpcInputQueue& input_queue;
    CpcFrameExchange& frame_exchange;
    EmulationCommandQueue& emulation_command_queue;
    FrameReadyCallback frame_ready_callback;
    UiStateCallback ui_state_callback;
    MessageBoxCallback msgbox_callback;
    DiskChangedCallback disk_changed_callback;
    TapeChangedCallback tape_changed_callback;
    MachineConfigurationCallback machine_configuration_callback;
    JoystickStateCallback joystick_state_callback;
    RuntimeStatusCallback runtime_status_callback;
    ALCdevice *alc_device;
    ALCcontext *alc_context;
    ALuint alc_sound_source;
    std::atomic<ALuint> wave_event_source{0};
    LPALEVENTCALLBACKSOFT set_wave_event_callback = nullptr;
    int alc_wave_buffer_sz;
    float timer;
    float scanline_intensity;
    float rgb_shift;
    float monitor_snow;
    float long_wave_distortion;
    float short_wave_distortion;
    float contrast;
    float brightness;
    float cornersize;
    float cornersmooth;
    float curvature;
    int vertical_hold;
    MonitorType monitor_type;
    MonitorApertureSettings monitor_aperture;
    float gt_beam_fwhm = MonitorSettings{}.gt_beam_fwhm;
    CtmMaskSettings ctm_mask;
    bool phosphor_persistence = MonitorSettings{}.phosphor_persistence;
    std::uint64_t phosphor_generation = 0;
    MachineConfiguration machine_configuration;
    EmulationSpeedSettings emulation_speed_settings;
    int num_wave_buffers;
    ALuint *alc_sound_buffers;
    word debugger_disassembly_address;
    int debugger_disassembly_line_count;
    word debugger_stack_address;
    int debugger_stack_line_count;
    word debugger_hexdump_address;
    int debugger_hexdump_line_count;
    DebuggerDiscViewState debugger_disc_view;
    std::optional<DebuggerInstructionResult> debugger_instruction_result;

    SDL_Event event;
    std::array<KeyMap, 2> keyboard_translations;
    KeyboardConfiguration keyboard_configuration = default_keyboard_configuration();
    int keyboard_layer = 0;
    std::vector<OpenJoystick> joysticks;
    ALenum alc_format;
    JoystickConfigurations joystick_configurations;
    SoundDatas sound_datas;
    std::vector<ScreenshotRequest> pending_screenshots;
    EmulationRuntimeStatus last_runtime_status;
    bool runtime_status_published = false;
    std::optional<GdbRsp::Controller> gdb_controller;

    void init_main();
    void init_keyboard();
    int translate_key(const CpcKeyEvent& event) const;
    void process_keyboard_events();
    void save_raw_screenshot(const std::string& filename);
    void process_command(const EmulationMessage& msg);
    void apply_machine_configuration(MachineConfiguration configuration);
    bool try_apply_machine_configuration(const MachineConfiguration& configuration);
    void navigate_debugger(DebuggerNavigation navigation, word address);
    void set_debugger_disassembly_line_count(int line_count);
    void set_debugger_stack_address(word address);
    void set_debugger_stack_line_count(int line_count);
    void set_debugger_hexdump_address(word address);
    void set_debugger_hexdump_line_count(int line_count);
    void set_debugger_disc_view(DebuggerDiscViewState state);
    EmulationUiState create_ui_state();
    void request_msgbox(MessageBoxIcon icon, const std::string& title, const std::string& message);
    void delete_wave_stream();
    void delete_wave_buffer();
    void create_wave_buffer();
    void register_wave_events();
    static void AL_APIENTRY wave_event_callback(ALenum type, ALuint source, ALuint count,
                                               ALsizei length, const ALchar* message, void* user_data) noexcept;
    void close_joysticks();
    void grab_joysticks();
    void publish_joystick_state();
    void publish_runtime_status();
    int configured_port(SDL_JoystickID instance_id) const;
    void release_joystick_port(int port);
    void destroy_object();
};

#endif // ANYCPC_HPP
