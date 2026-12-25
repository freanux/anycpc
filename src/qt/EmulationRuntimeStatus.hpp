#ifndef EMULATIONRUNTIMESTATUS_HPP
#define EMULATIONRUNTIMESTATUS_HPP

#include <array>

struct EmulationRuntimeStatus {
    std::array<bool, 2> drive_active{};
    int keyboard_layer = 0;
    int emulation_speed_percent = 0;
    int fps = 0;
    bool insane_mode = false;

    bool operator==(const EmulationRuntimeStatus& other) const
    {
        return drive_active == other.drive_active &&
               keyboard_layer == other.keyboard_layer &&
               emulation_speed_percent == other.emulation_speed_percent &&
               fps == other.fps &&
               insane_mode == other.insane_mode;
    }

    bool operator!=(const EmulationRuntimeStatus& other) const
    {
        return !(*this == other);
    }
};

#endif // EMULATIONRUNTIMESTATUS_HPP
