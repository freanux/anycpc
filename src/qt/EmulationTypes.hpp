#ifndef EMULATIONTYPES_HPP
#define EMULATIONTYPES_HPP

enum class MonitorType {
    Green,
    Grayscale,
    Amber,
    Colour
};

enum class ModelType {
    CPC464,
    CPC664,
    CPC6128,
    Custom
};

enum class ComputerBrand {
    Isp,
    Triumph,
    Saisho,
    Solavox,
    Awa,
    Schneider,
    Orion,
    Amstrad
};

enum class MemorySize {
    K64,
    K128,
    K576
};

struct EmulationSpeedSettings {
    int percent = 100;
    bool insane_mode = false;
};

struct MonitorSettings {
    float brightness = 0.0f;
    float contrast = 1.0f;
    int vertical_hold = 0;
    float scanline_intensity = 0.075f;
    float rgb_shift = 0.5f;
    float monitor_snow = 0.075f;
    float long_wave_distortion = 0.125f;
    float short_wave_distortion = 0.125f;
    float curvature = 0.35f;
    float border_rounding = 0.025f;
    float corner_smoothness = 360.0f;
    bool phosphor_persistence = true;
};

#endif // EMULATIONTYPES_HPP
