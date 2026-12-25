#include "VDU.hpp"

#include <algorithm>
#include <cstdlib>

const int VDU::ScreenWidth = 768;
const int VDU::ScreenHeight = 540;
const int VDU::MaxDrawn = VDU::ScreenHeight / 2 - 1;
const int VDU::VerticalCenteringReference = 250;

VDU::VDU() : video(new rgb_t[ScreenHeight * ScreenWidth]) {
    reset();
    set_vhold(0);
}

VDU::~VDU() {
    delete[] video;
}

void VDU::reset() {
    lines_since_frame_start = 0;
    oscillator_period = NominalLinePeriod;
    scan_period = NominalLinePeriod;
    raster_clock = 0;
    hsync_start = 0;
    previous_hsync_end = 0;
}

void VDU::set_vhold(int value) {
    vsync_acceptance_threshold = static_cast<word>(value + DefaultVSyncThreshold);
    frame_timeout_threshold = static_cast<word>(vsync_acceptance_threshold + VSyncThresholdRange);
}

void VDU::begin_hsync(int dot) {
    hsync_start = raster_clock + dot * SubpixelsPerDot;
}

int64_t VDU::hsync_age_in_subpixels(int dot) const {
    return raster_clock + dot * SubpixelsPerDot - hsync_start;
}

void VDU::end_hsync(int dot) {
    const int dot_offset = dot * SubpixelsPerDot;
    const int64_t pulse_end = raster_clock + dot_offset;
    const int64_t interval = pulse_end - previous_hsync_end;
    if (interval < MinSyncInterval) {
        return;
    }
    previous_hsync_end = pulse_end;

    // The CTM644 service manual (drawing 1-3454, IC401) and Sanyo LA7800
    // data sheet (ENN725F, p. 3) show a sync separator and an AFC-controlled
    // horizontal oscillator. This digital approximation filters the input
    // period and steers retrace toward the pulse center independently.
    // The feedback gains and capture window are emulator parameters.
    const int64_t measured_period = interval > 3 * NominalLinePeriod / 2 ? interval / 2 : interval;
    // A pulse outside the capture window must not steer horizontal retrace.
    if (std::abs(measured_period - NominalLinePeriod) > LockTolerance) {
        return;
    }
    const int error = static_cast<int>(measured_period) - oscillator_period;
    // Round away from zero so the discrete filter converges exactly.
    oscillator_period += (error + 3 * ((error > 0) - (error < 0))) / 4;

    const int64_t pulse_width = pulse_end - hsync_start;
    if (pulse_width >= oscillator_period) {
        return;
    }

    const int pulse_center = beam_x_subpixels + HorizontalRetraceWidth + dot_offset - static_cast<int>(pulse_width / 2);
    int phase_error = pulse_center;
    // The reference may be closer to the next retrace than to the last one.
    if (phase_error > scan_period / 2) {
        phase_error -= scan_period;
    }
    // A one-subpixel phase error still needs a nonzero correction.
    const int phase_correction = phase_error / 2 + phase_error % 2;
    scan_period = oscillator_period + std::clamp(phase_correction, -MaxPhaseCorrection, MaxPhaseCorrection);
}

void VDU::complete_frame(rgb_t black) {
    if (framebuffer_y >= 0 && framebuffer_y < MaxDrawn) {
        std::fill_n(video + framebuffer_y * ScreenWidth, (MaxDrawn - framebuffer_y + 1) * ScreenWidth, black);
    }
    frame_completed = 1;
    // For an odd difference, center toward the smaller framebuffer row.
    framebuffer_y = (VerticalCenteringReference - lines_since_frame_start) >> 1;
    lines_since_frame_start = 0;
}
