#ifndef KEYBOARDMAPPING_HPP
#define KEYBOARDMAPPING_HPP

#include <array>
#include <cstdint>
#include <string>

enum class KeyboardLayout {
    Qwerty,
    Azerty
};

struct HostKey {
    std::uint32_t scan_code = 0;
    std::string name;

    bool is_assigned() const { return scan_code != 0; }
};

using KeyboardMapping =
    std::array<std::array<std::array<HostKey, 2>, 2>, 152>;

struct KeyboardConfiguration {
    KeyboardLayout layout = KeyboardLayout::Qwerty;
    KeyboardMapping mapping{};
};

KeyboardConfiguration default_keyboard_configuration();

#endif // KEYBOARDMAPPING_HPP
