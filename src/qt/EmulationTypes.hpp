#ifndef EMULATIONTYPES_HPP
#define EMULATIONTYPES_HPP

#include <algorithm>
#include <array>
#include <cmath>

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
    float gaussian_fwhm = 0.90f;
    bool raster_bypass = false;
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
    CtmMaskParameter{"gaussianFwhm", &CtmMaskSettings::gaussian_fwhm, 0.60, 1.20, 0.01}
};

inline constexpr float GtBeamFwhmMin = 0.35f;
inline constexpr float GtBeamFwhmMax = 0.85f;

struct HorizontalAperture {
    int width;
    float center;
};

inline constexpr HorizontalAperture GtReferenceAperture{728, 384.0f};
inline constexpr HorizontalAperture CtmReferenceAperture{746, 379.0f};
// Active picture width-to-height ratios measured on a GT65 and a CTM644-2.
inline constexpr double GtReferenceWidthScale = (230.0 / 152.0) / (240.0 / 155.0);

struct MonitorApertureSettings {
    HorizontalAperture gt = GtReferenceAperture;
    HorizontalAperture ctm = CtmReferenceAperture;
    bool full_width = false;
    bool gt_reference_aspect = false;

    HorizontalAperture effective(MonitorType type, int source_width) const {
        const float source_center = source_width * 0.5f;
        if (full_width) return {source_width, source_center};
        const auto& aperture = type == MonitorType::CtmColour ? ctm : gt;
        const int width = std::clamp(aperture.width, 1, source_width);
        const float half_width = width * 0.5f;
        const float center = std::isfinite(aperture.center) ? aperture.center : source_center;
        return {width, std::clamp(center, half_width, source_width - half_width)};
    }
};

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
    MonitorApertureSettings aperture;
};

#endif // EMULATIONTYPES_HPP
