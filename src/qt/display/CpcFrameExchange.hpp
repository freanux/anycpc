#ifndef CPCFRAMEEXCHANGE_HPP
#define CPCFRAMEEXCHANGE_HPP

#include "EmulationTypes.hpp"
#include "Types.hpp"

#include <array>
#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

struct CpcPresentationFrame {
    std::vector<rgb_t> pixels;
    float timer = 0.0f;
    MonitorType monitor_type = MonitorType::CtmColour;
    HorizontalAperture aperture = CtmReferenceAperture;
    float gt_beam_fwhm = MonitorSettings{}.gt_beam_fwhm;
    CtmMaskSettings ctm_mask;
    bool phosphor_persistence = MonitorSettings{}.phosphor_persistence;
    std::uint64_t phosphor_generation = 0;
    std::uint64_t sequence = 0;
    float scanline_intensity = MonitorSettings{}.scanline_intensity;
    float rgb_shift = 0.5f;
    float monitor_snow = 0.0f;
    float long_wave_distortion = 0.0f;
    float short_wave_distortion = 0.125f;
    float contrast = 1.0f;
    float brightness = 0.0f;
    float cornersize = 0.025f;
    float cornersmooth = 360.0f;
    float curvature = 0.35f;
    bool show_beam = false;
    float beam_x = 0.0f;
    float beam_y = 0.0f;
};

class CpcFrameExchange final
{
public:
    struct AcquiredFrame {
        const CpcPresentationFrame *frame = nullptr;
        const CpcPresentationFrame *previous = nullptr;
        std::vector<std::string> display_screenshots;
        int index = -1;
    };

    CpcFrameExchange(int width, int height);

    // Called by the single emulation producer. Returns true when the GUI must
    // be notified; further frames are coalesced until the GUI consumes one.
    bool publish(const rgb_t *pixels, const CpcPresentationFrame& state,
                 std::vector<std::string> display_screenshots, bool completed_frame);

    // Called only by the GUI/presentation thread.
    AcquiredFrame acquire_latest();
    void release(AcquiredFrame& acquired);

    // Allows the producer to notify the GUI again when presentation had to be
    // deferred, for example while the native window is not exposed.
    void rearm_notification();

private:
    std::mutex mutex;
    // A held GUI pair, the producer's latest pair, and one slot to write.
    // The pending presentation can also be a standalone debugger frame.
    std::array<CpcPresentationFrame, 6> frames;
    std::vector<std::string> pending_display_screenshots;
    int pixel_count;
    int latest_index = -1;
    int current_completed_index = -1;
    int previous_completed_index = -1;
    int reading_index = -1;
    int reading_previous_index = -1;
    std::uint64_t sequence = 0;
    bool notification_pending = false;
};

#endif // CPCFRAMEEXCHANGE_HPP
