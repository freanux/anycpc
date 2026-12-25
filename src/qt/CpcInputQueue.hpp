#ifndef CPCINPUTQUEUE_HPP
#define CPCINPUTQUEUE_HPP

#include <cstdint>
#include <mutex>
#include <vector>

struct CpcKeyEvent {
    std::uint32_t scan_code;
    bool pressed;
    bool keyboard_layer_toggle = false;
};

class CpcInputQueue final
{
public:
    void push(CpcKeyEvent event)
    {
        std::lock_guard<std::mutex> lock(mutex);
        events.push_back(event);
    }

    std::vector<CpcKeyEvent> take()
    {
        std::vector<CpcKeyEvent> result;
        std::lock_guard<std::mutex> lock(mutex);
        result.swap(events);
        return result;
    }

private:
    std::mutex mutex;
    std::vector<CpcKeyEvent> events;
};

#endif // CPCINPUTQUEUE_HPP
