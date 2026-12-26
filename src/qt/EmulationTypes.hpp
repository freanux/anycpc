#ifndef EMULATIONTYPES_HPP
#define EMULATIONTYPES_HPP

#include <array>

enum class MonitorType {
    Green,
    Grayscale,
    Amber,
    CtmColour = 4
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

struct CtmMaskSettings {
    float face_width_mm = 286.0f;
    float face_height_mm = 196.0f;
    float pitch_x_mm = 0.65f;
    float pitch_y_mm = 0.60f;
    float element_width = 0.205f;
    float element_height = 0.73f;
    float stagger = 0.50f;
    float strength = 0.85f;
    float white_level = 0.58f;
    float beam_height = 0.75f;
};

struct CtmMaskParameter {
    const char *key;
    float CtmMaskSettings::*value;
    double minimum;
    double maximum;
    double step;
};

inline constexpr std::array CtmMaskParameters{
    CtmMaskParameter{"faceWidthMm", &CtmMaskSettings::face_width_mm, 100., 450., 1.},
    CtmMaskParameter{"faceHeightMm", &CtmMaskSettings::face_height_mm, 80., 330., 1.},
    CtmMaskParameter{"pitchXMm", &CtmMaskSettings::pitch_x_mm, 0.20, 1.50, 0.005},
    CtmMaskParameter{"pitchYMm", &CtmMaskSettings::pitch_y_mm, 0.20, 1.50, 0.005},
    CtmMaskParameter{"elementWidth", &CtmMaskSettings::element_width, 0.05, 0.29, 0.005},
    CtmMaskParameter{"elementHeight", &CtmMaskSettings::element_height, 0.10, 0.98, 0.01},
    CtmMaskParameter{"stagger", &CtmMaskSettings::stagger, 0., 1., 0.01},
    CtmMaskParameter{"strength", &CtmMaskSettings::strength, 0., 1., 0.01},
    CtmMaskParameter{"whiteLevel", &CtmMaskSettings::white_level, 0.10, 1., 0.01},
    CtmMaskParameter{"beamHeight", &CtmMaskSettings::beam_height, 0.10, 1., 0.01}
};

inline constexpr float GtBeamFwhmMin = 0.35f;
inline constexpr float GtBeamFwhmMax = 0.85f;

struct MonitorSettings {
    float brightness = 0.0f;
    float contrast = 1.0f;
    int vertical_hold = 0;
    float scanline_intensity = 1.0f;
    float rgb_shift = 0.5f;
    float monitor_snow = 0.075f;
    float long_wave_distortion = 0.125f;
    float short_wave_distortion = 0.125f;
    float curvature = 0.35f;
    float border_rounding = 0.025f;
    float corner_smoothness = 360.0f;
    bool phosphor_persistence = true;
    float gt_beam_fwhm = 0.50f;
    CtmMaskSettings ctm_mask;
};

#endif // EMULATIONTYPES_HPP
