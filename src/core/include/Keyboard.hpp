#ifndef _KEYBOARD_HPP_
#define _KEYBOARD_HPP_

#include "Types.hpp"

#include <array>

inline constexpr auto keyboard_matrix_bit_masks = [] {
    std::array<byte, 8> masks{};
    for (unsigned int bit = 0; bit < masks.size(); ++bit) {
        masks[bit] = static_cast<byte>(1u << bit);
    }
    return masks;
}();

class Keyboard {
    friend class CPC;

private:
    Keyboard(const Keyboard&);
    Keyboard& operator=(const Keyboard&);

public:
    enum Type {
        TypeQWERTY = 0,
        TypeAZERTY
    };

    Keyboard(Type type);

    static const int KeyUp = 0;
    static const int KeyRight = 1;
    static const int KeyDown = 2;
    static const int KeyNumpadF9 = 3;
    static const int KeyNumpadF6 = 4;
    static const int KeyNumpadF3 = 5;
    static const int KeyNumpadEnter = 6;
    static const int KeyNumpadPeriod = 7;

    static const int KeyLeft = 16;
    static const int KeyCopy = 17;
    static const int KeyNumpadF7 = 18;
    static const int KeyNumpadF8 = 19;
    static const int KeyNumpadF5 = 20;
    static const int KeyNumpadF1 = 21;
    static const int KeyNumpadF2 = 22;
    static const int KeyNumpadF0 = 23;

    static const int KeyClr = 32;
    static const int KeySquareBracketOpen = 33;
    static const int KeyReturn = 34;
    static const int KeySquareBracketClose = 35;
    static const int KeyNumpadF4 = 36;
    static const int KeyShift = 37;
    static const int KeyBackslash = 38;
    static const int KeyControl = 39;

    static const int KeyPower = 48;
    static const int KeyEqual = 49;
    static const int KeyAt = 50;
    static const int KeyP = 51;
    static const int KeyPlus = 52;
    static const int KeyMultiply = 53;
    static const int KeyQuestion = 54;
    static const int KeyPointyBracketClose = 55;

    static const int Key0 = 64;
    static const int Key9 = 65;
    static const int KeyO = 66;
    static const int KeyI = 67;
    static const int KeyL = 68;
    static const int KeyK = 69;
    static const int KeyM = 70;
    static const int KeyPointyBracketOpen = 71;

    static const int Key8 = 80;
    static const int Key7 = 81;
    static const int KeyU = 82;
    static const int KeyY = 83;
    static const int KeyH = 84;
    static const int KeyJ = 85;
    static const int KeyN = 86;
    static const int KeySpacebar = 87;

    static const int Key6Joy1Up = 96;
    static const int Key5Joy1Down = 97;
    static const int KeyRJoy1Left = 98;
    static const int KeyTJoy1Right = 99;
    static const int KeyGJoy1Fire2 = 100;
    static const int KeyFJoy1Fire1 = 101;
    static const int KeyB = 102;
    static const int KeyV = 103;

    static const int Key4 = 112;
    static const int Key3 = 113;
    static const int KeyE = 114;
    static const int KeyW = 115;
    static const int KeyS = 116;
    static const int KeyD = 117;
    static const int KeyC = 118;
    static const int KeyX = 119;

    static const int Key1 = 128;
    static const int Key2 = 129;
    static const int KeyEsc = 130;
    static const int KeyQ = 131;
    static const int KeyTab = 132;
    static const int KeyA = 133;
    static const int KeyCapsLock = 134;
    static const int KeyZ = 135;

    static const int KeyJoy0Up = 144;
    static const int KeyJoy0Down = 145;
    static const int KeyJoy0Left = 146;
    static const int KeyJoy0Right = 147;
    static const int KeyJoy0Fire2 = 148;
    static const int KeyJoy0Fire1 = 149;
    static const int KeyUnused = 150;
    static const int KeyDel = 151;

protected:
    typedef struct {
        int key;
        int alt_key;
    } autotype_t;

    byte matrix[16];

    void reset();
    void reset_matrix();
    void set_keyboard_type(Type type);
    Type get_keyboard_type() const;

private:
    Type type;
    byte scanline;

    autotype_t atkeys[256];

    void map_autotype();
};

#endif
