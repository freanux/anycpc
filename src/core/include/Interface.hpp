#ifndef _INTERFACE_HPP_
#define _INTERFACE_HPP_

#include "Types.hpp"
#include "Exception.hpp"
#include "DataReader.hpp"

class InterfaceException : public Exception {
public:
    InterfaceException(const char *msg) : Exception(msg) { }
    InterfaceException(const std::string& msg) : Exception(msg) { }
};

class Interface {
    friend class PSG8912;
    friend class FDC;
    friend class SoundController;

private:
    Interface(const Interface&);
    Interface& operator=(const Interface&);

public:
    Interface();
    virtual ~Interface();

    enum RenderMode {
        RenderModeFrame = 0,
        RenderModeDebugger
    };

protected:
    int frequency;
    int channels;
    int bits;
    byte *wave_buffer;

    // virtual graphic stuff
    virtual void render(RenderMode) = 0;

    // virtual sound stuff
    virtual int load_sound(const DataReader& data, bool loop) = 0;
    virtual void play_sound(int identifier) = 0;
    virtual void stop_sound(int identifier) = 0;
    virtual void stop_all_sounds() = 0;
    virtual void set_sound_volume(int identifier, float value) = 0;
    virtual void set_sound_pitch(int identifier, float value) = 0;

    // virtual wave stuff
    virtual void set_wave_volume(float v) = 0;
    virtual bool are_wave_buffers_processed() const = 0;
    virtual void requeue_wave_buffers(int buffer_size) = 0;

    // wave stuff
    int get_frequency() const;
    int get_channels() const;
    int get_bits() const;
    byte *get_wave_buffer() const;
};

#endif
