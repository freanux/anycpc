#include "KeyboardMapping.hpp"
#include "Keyboard.hpp"

#include <linux/input-event-codes.h>

namespace {

constexpr std::uint32_t XkbOffset = 8;

void assign(KeyboardMapping& mapping, int cpc_key, int alternative,
            int evdev_code, const char *name)
{
    mapping[cpc_key][0][alternative] = {
        static_cast<std::uint32_t>(evdev_code) + XkbOffset, name
    };
}

void clear_scan_code(KeyboardMapping& mapping, int layer,
                     std::uint32_t scan_code)
{
    for (auto& cpc_key : mapping) {
        for (HostKey& host_key : cpc_key[layer]) {
            if (host_key.scan_code == scan_code) host_key = {};
        }
    }
}

void assign_layer(KeyboardMapping& mapping, int cpc_key, int layer,
                  int alternative, int evdev_code, const char *name)
{
    mapping[cpc_key][layer][alternative] = {
        static_cast<std::uint32_t>(evdev_code) + XkbOffset, name
    };
}

}

KeyboardConfiguration default_keyboard_configuration()
{
    KeyboardConfiguration result;
    KeyboardMapping& mapping = result.mapping;

    assign(mapping, Keyboard::KeyNumpadPeriod, 0, KEY_KPDOT, "Num .");
    assign(mapping, Keyboard::KeyNumpadEnter, 0, KEY_KPENTER, "Num Enter");
    assign(mapping, Keyboard::KeyNumpadF3, 0, KEY_KP3, "Num 3");
    assign(mapping, Keyboard::KeyNumpadF6, 0, KEY_KP6, "Num 6");
    assign(mapping, Keyboard::KeyNumpadF9, 0, KEY_KP9, "Num 9");
    assign(mapping, Keyboard::KeyDown, 0, KEY_DOWN, "Down");
    assign(mapping, Keyboard::KeyRight, 0, KEY_RIGHT, "Right");
    assign(mapping, Keyboard::KeyUp, 0, KEY_UP, "Up");

    assign(mapping, Keyboard::KeyNumpadF0, 0, KEY_KP0, "Num 0");
    assign(mapping, Keyboard::KeyNumpadF2, 0, KEY_KP2, "Num 2");
    assign(mapping, Keyboard::KeyNumpadF1, 0, KEY_KP1, "Num 1");
    assign(mapping, Keyboard::KeyNumpadF5, 0, KEY_KP5, "Num 5");
    assign(mapping, Keyboard::KeyNumpadF8, 0, KEY_KP8, "Num 8");
    assign(mapping, Keyboard::KeyNumpadF7, 0, KEY_KP7, "Num 7");
    assign(mapping, Keyboard::KeyCopy, 0, KEY_LEFTALT, "Left Alt");
    assign(mapping, Keyboard::KeyLeft, 0, KEY_LEFT, "Left");

    assign(mapping, Keyboard::KeyControl, 0, KEY_LEFTCTRL, "Left Ctrl");
    assign(mapping, Keyboard::KeyControl, 1, KEY_RIGHTCTRL, "Right Ctrl");
    assign(mapping, Keyboard::KeyBackslash, 0, KEY_102ND, "102nd");
    assign(mapping, Keyboard::KeyShift, 0, KEY_LEFTSHIFT, "Left Shift");
    assign(mapping, Keyboard::KeyShift, 1, KEY_RIGHTSHIFT, "Right Shift");
    assign(mapping, Keyboard::KeyNumpadF4, 0, KEY_KP4, "Num 4");
    assign(mapping, Keyboard::KeySquareBracketClose, 0, KEY_BACKSLASH, "Backslash");
    assign(mapping, Keyboard::KeyReturn, 0, KEY_ENTER, "Enter");
    assign(mapping, Keyboard::KeySquareBracketOpen, 0, KEY_RIGHTBRACE, "Right bracket");
    assign(mapping, Keyboard::KeyClr, 0, KEY_DELETE, "Delete");

    assign(mapping, Keyboard::KeyPointyBracketClose, 0, KEY_DOT, "Period");
    assign(mapping, Keyboard::KeyQuestion, 0, KEY_SLASH, "Slash");
    assign(mapping, Keyboard::KeyMultiply, 0, KEY_SEMICOLON, "Semicolon");
    assign(mapping, Keyboard::KeyPlus, 0, KEY_APOSTROPHE, "Apostrophe");
    assign(mapping, Keyboard::KeyP, 0, KEY_P, "P");
    assign(mapping, Keyboard::KeyAt, 0, KEY_LEFTBRACE, "Left bracket");
    assign(mapping, Keyboard::KeyEqual, 0, KEY_MINUS, "Minus");
    assign(mapping, Keyboard::KeyPower, 0, KEY_EQUAL, "Equal");

    assign(mapping, Keyboard::KeyPointyBracketOpen, 0, KEY_COMMA, "Comma");
    assign(mapping, Keyboard::KeyM, 0, KEY_M, "M");
    assign(mapping, Keyboard::KeyK, 0, KEY_K, "K");
    assign(mapping, Keyboard::KeyL, 0, KEY_L, "L");
    assign(mapping, Keyboard::KeyI, 0, KEY_I, "I");
    assign(mapping, Keyboard::KeyO, 0, KEY_O, "O");
    assign(mapping, Keyboard::Key9, 0, KEY_9, "9");
    assign(mapping, Keyboard::Key0, 0, KEY_0, "0");

    assign(mapping, Keyboard::KeySpacebar, 0, KEY_SPACE, "Space");
    assign(mapping, Keyboard::KeyN, 0, KEY_N, "N");
    assign(mapping, Keyboard::KeyJ, 0, KEY_J, "J");
    assign(mapping, Keyboard::KeyH, 0, KEY_H, "H");
    assign(mapping, Keyboard::KeyY, 0, KEY_Y, "Y");
    assign(mapping, Keyboard::KeyU, 0, KEY_U, "U");
    assign(mapping, Keyboard::Key7, 0, KEY_7, "7");
    assign(mapping, Keyboard::Key8, 0, KEY_8, "8");

    assign(mapping, Keyboard::KeyV, 0, KEY_V, "V");
    assign(mapping, Keyboard::KeyB, 0, KEY_B, "B");
    assign(mapping, Keyboard::KeyFJoy1Fire1, 0, KEY_F, "F");
    assign(mapping, Keyboard::KeyGJoy1Fire2, 0, KEY_G, "G");
    assign(mapping, Keyboard::KeyTJoy1Right, 0, KEY_T, "T");
    assign(mapping, Keyboard::KeyRJoy1Left, 0, KEY_R, "R");
    assign(mapping, Keyboard::Key5Joy1Down, 0, KEY_5, "5");
    assign(mapping, Keyboard::Key6Joy1Up, 0, KEY_6, "6");

    assign(mapping, Keyboard::KeyX, 0, KEY_X, "X");
    assign(mapping, Keyboard::KeyC, 0, KEY_C, "C");
    assign(mapping, Keyboard::KeyD, 0, KEY_D, "D");
    assign(mapping, Keyboard::KeyS, 0, KEY_S, "S");
    assign(mapping, Keyboard::KeyW, 0, KEY_W, "W");
    assign(mapping, Keyboard::KeyE, 0, KEY_E, "E");
    assign(mapping, Keyboard::Key3, 0, KEY_3, "3");
    assign(mapping, Keyboard::Key4, 0, KEY_4, "4");

    assign(mapping, Keyboard::KeyZ, 0, KEY_Z, "Z");
    assign(mapping, Keyboard::KeyCapsLock, 0, KEY_CAPSLOCK, "Caps Lock");
    assign(mapping, Keyboard::KeyA, 0, KEY_A, "A");
    assign(mapping, Keyboard::KeyTab, 0, KEY_TAB, "Tab");
    assign(mapping, Keyboard::KeyQ, 0, KEY_Q, "Q");
    assign(mapping, Keyboard::KeyEsc, 0, KEY_ESC, "Escape");
    assign(mapping, Keyboard::Key2, 0, KEY_2, "2");
    assign(mapping, Keyboard::Key1, 0, KEY_1, "1");
    assign(mapping, Keyboard::KeyDel, 0, KEY_BACKSPACE, "Backspace");

    for (size_t key = 0; key < mapping.size(); ++key) {
        mapping[key][1] = mapping[key][0];
    }

    const int keypad_codes[] = {
        KEY_KP0, KEY_KP1, KEY_KP2, KEY_KP3, KEY_KP4,
        KEY_KP5, KEY_KP6, KEY_KP7, KEY_KP8, KEY_KP9, KEY_KPDOT
    };
    for (int evdev_code : keypad_codes) {
        clear_scan_code(mapping, 1,
                        static_cast<std::uint32_t>(evdev_code) + XkbOffset);
    }
    assign_layer(mapping, Keyboard::KeyJoy0Up, 1, 0, KEY_KP8, "Num 8");
    assign_layer(mapping, Keyboard::KeyJoy0Down, 1, 0, KEY_KP2, "Num 2");
    assign_layer(mapping, Keyboard::KeyJoy0Left, 1, 0, KEY_KP4, "Num 4");
    assign_layer(mapping, Keyboard::KeyJoy0Right, 1, 0, KEY_KP6, "Num 6");
    assign_layer(mapping, Keyboard::KeyJoy0Fire2, 1, 0, KEY_KP5, "Num 5");
    assign_layer(mapping, Keyboard::KeyJoy0Fire1, 1, 0, KEY_KP0, "Num 0");

    return result;
}
