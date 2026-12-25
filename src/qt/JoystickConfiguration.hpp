#ifndef JOYSTICKCONFIGURATION_HPP
#define JOYSTICKCONFIGURATION_HPP

#include <array>
#include <cstdint>
#include <string>
#include <vector>

struct JoystickConfiguration {
    bool enabled = false;
    std::string device_guid;
    int device_occurrence = 0;
    int horizontal_axis = 0;
    int vertical_axis = 1;
    bool invert_horizontal = false;
    bool invert_vertical = false;
    int dead_zone_horizontal = 16000;
    int dead_zone_vertical = 16000;
    int fire_1_button = 0;
    int fire_2_button = 1;
};

using JoystickConfigurations = std::array<JoystickConfiguration, 2>;

struct JoystickDeviceState {
    std::int32_t instance_id = -1;
    std::string guid;
    int occurrence = 0;
    std::string name;
    std::vector<std::int16_t> axes;
    std::vector<bool> buttons;
};

struct JoystickSnapshot {
    std::vector<JoystickDeviceState> devices;
};

#endif // JOYSTICKCONFIGURATION_HPP
