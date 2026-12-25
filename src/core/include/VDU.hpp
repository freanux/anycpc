#ifndef _VDU_HPP_
#define _VDU_HPP_

#include "Types.hpp"

class VDU {
    friend class CRTC;
    friend class CPC;

private:
    VDU(const VDU&);
    VDU& operator=(const VDU&);

public:
    static const int ScreenWidth;
    static const int ScreenHeight;
    static const int MaxDrawn;
    static const int VerticalCenteringReference;

    VDU();
    ~VDU();

    void set_vhold(int value);

    rgb_t* video;

private:
    static constexpr int SubpixelsPerDot = 16;
    static constexpr int DotsPerCharacter = 16;
    static constexpr int SubpixelsPerCharacter = DotsPerCharacter * SubpixelsPerDot;
    // ITU-R BT.470-6 Table 1-1 gives a nominal 64 us line, or 64 CPC character
    // clocks. Ten clocks of retrace preserve the framebuffer calibration.
    static constexpr int NominalLinePeriod = 64 * SubpixelsPerCharacter;
    static constexpr int HorizontalRetraceWidth = 10 * SubpixelsPerCharacter;
    static constexpr int LockTolerance = SubpixelsPerCharacter;
    static constexpr int MinSyncInterval = 3 * NominalLinePeriod / 4;
    static constexpr int MaxPhaseCorrection = SubpixelsPerCharacter / 4;
    static constexpr int DefaultVSyncThreshold = 295;
    static constexpr int VSyncThresholdRange = 50;

    int beam_x_subpixels = 0;
    int lines_since_frame_start;
    int framebuffer_y = 0;
    byte frame_completed = 0;
    word vsync_acceptance_threshold;
    word frame_timeout_threshold;
    int64_t raster_clock;
    int64_t hsync_start;
    int64_t previous_hsync_end;
    int oscillator_period;
    int scan_period;

    void reset();
    void advance_beam_by_character() {
        raster_clock += SubpixelsPerCharacter;
        beam_x_subpixels += SubpixelsPerCharacter;
        if (beam_x_subpixels + HorizontalRetraceWidth < scan_period) {
            return;
        }

        beam_x_subpixels -= scan_period;
        scan_period = oscillator_period;
        ++framebuffer_y;
        ++lines_since_frame_start;
    }
    int beam_x_in_frame() const {
        return beam_x_subpixels / SubpixelsPerDot - DotsPerCharacter;
    }
    void begin_hsync(int dot = 0);
    int64_t hsync_age_in_subpixels(int dot) const;
    void end_hsync(int dot = 0);
    void complete_frame(rgb_t black);
};

#endif
