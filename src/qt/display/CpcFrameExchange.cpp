#include "CpcFrameExchange.hpp"

#include <algorithm>
#include <iterator>

CpcFrameExchange::CpcFrameExchange(int width, int height)
    : pixel_count(width * height)
{
    for (CpcPresentationFrame& frame : frames) {
        frame.pixels.resize(static_cast<size_t>(pixel_count));
    }
}

bool CpcFrameExchange::publish(
    const rgb_t *pixels, const CpcPresentationFrame& state,
    std::vector<std::string> display_screenshots, bool completed_frame)
{
    std::unique_lock<std::mutex> lock(mutex);
    if (current_completed_index >= 0 &&
        frames[current_completed_index].phosphor_generation != state.phosphor_generation) {
        current_completed_index = -1;
        previous_completed_index = -1;
    }

    // A refresh of the running display can use the already completed frame.
    if (!completed_frame && !state.show_beam && state.phosphor_persistence && current_completed_index >= 0) {
        latest_index = current_completed_index;
    } else {
        int write_index = 0;
        while (write_index == latest_index || write_index == current_completed_index ||
               write_index == previous_completed_index || write_index == reading_index ||
               write_index == reading_previous_index) {
            ++write_index;
        }
        lock.unlock();
        CpcPresentationFrame& target = frames[write_index];
        std::vector<rgb_t> pixel_storage = std::move(target.pixels);
        target = state;
        target.pixels = std::move(pixel_storage);
        target.sequence = ++sequence;
        std::copy_n(pixels, pixel_count, target.pixels.begin());
        lock.lock();

        if (completed_frame) {
            previous_completed_index = current_completed_index;
            current_completed_index = write_index;
        }
        latest_index = write_index;
    }
    pending_display_screenshots.insert(
        pending_display_screenshots.end(),
        std::make_move_iterator(display_screenshots.begin()),
        std::make_move_iterator(display_screenshots.end()));
    if (notification_pending) return false;
    notification_pending = true;
    return true;
}

CpcFrameExchange::AcquiredFrame CpcFrameExchange::acquire_latest()
{
    std::lock_guard<std::mutex> lock(mutex);
    AcquiredFrame acquired;
    if (latest_index < 0) {
        notification_pending = false;
        return acquired;
    }
    reading_index = latest_index;
    reading_previous_index = latest_index == current_completed_index ? previous_completed_index : -1;
    latest_index = -1;
    notification_pending = false;
    acquired.frame = &frames[reading_index];
    if (reading_previous_index >= 0) acquired.previous = &frames[reading_previous_index];
    acquired.index = reading_index;
    acquired.display_screenshots.swap(pending_display_screenshots);
    return acquired;
}

void CpcFrameExchange::release(AcquiredFrame& acquired)
{
    std::lock_guard<std::mutex> lock(mutex);
    if (acquired.index == reading_index) {
        reading_index = -1;
        reading_previous_index = -1;
    }
    acquired.frame = nullptr;
    acquired.previous = nullptr;
    acquired.index = -1;
}

void CpcFrameExchange::rearm_notification()
{
    std::lock_guard<std::mutex> lock(mutex);
    notification_pending = false;
}
