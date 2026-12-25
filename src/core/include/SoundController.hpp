#ifndef _SOUNDCONTROLLER_HPP_
#define _SOUNDCONTROLLER_HPP_

#include "Interface.hpp"

class SoundController {
    friend class CPC;
    friend class FDC;

private:
    SoundController(const SoundController&);
    SoundController& operator=(const SoundController&);

public:
    SoundController(Interface& interface);

    void set_sound_enabled(bool state);
    bool get_sound_enabled() const;
    void set_sound_volume(float v);
    float get_sound_volume() const;
    void set_play_drive_noises(bool state);
    bool get_play_drive_noises() const;

private:
    Interface& interface;

    bool sound_enabled;
    float sound_volume;
    bool play_drive_noises;

    void update_volume();
};

#endif