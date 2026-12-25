#include "SoundController.hpp"

SoundController::SoundController(Interface& interface)
    : interface(interface), sound_enabled(true), sound_volume(1.0f),
      play_drive_noises(true) { }

void SoundController::set_sound_enabled(bool state) {
    sound_enabled = state;
    update_volume();
}

bool SoundController::get_sound_enabled() const {
    return sound_enabled;
}

void SoundController::set_sound_volume(float v) {
    if (v < 0.0f) v = 0.0f;
    if (v > 1.0f) v = 1.0f;
    update_volume();
}

float SoundController::get_sound_volume() const {
    return sound_volume;
}

void SoundController::set_play_drive_noises(bool state) {
    play_drive_noises = state;
    if (!state) {
        interface.stop_all_sounds();
    }
}

bool SoundController::get_play_drive_noises() const {
    return play_drive_noises;
}

void SoundController::update_volume() {
    if (!sound_enabled) {
        interface.stop_all_sounds();
    }
    interface.set_wave_volume(sound_enabled ? sound_volume : 0.0f);
}