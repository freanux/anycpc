#ifndef _TEXTURE_HPP_
#define _TEXTURE_HPP_

#include <SDL2/SDL_opengl.h>
#include "Exception.hpp"

class TextureException : public Exception {
public:
    TextureException(const char *msg) : Exception(msg) { }
    TextureException(const std::string& msg) : Exception(msg) { }
};

class Texture {
private:
    Texture(const Texture&);
    Texture& operator=(const Texture&);

public:
    enum Format {
        FormatRGB = GL_RGB,
        FormatRGBA = GL_RGBA,
        FormatRed = GL_RED,
        FormatGreen = GL_GREEN,
        FormatBlue = GL_BLUE
    };

    Texture(int w, int h, Format format, const void *data, bool clamp_to_edge);
    Texture(int w, int h, const void *data);
    Texture(int w, int h);
    ~Texture();
    void abandon() { handle = 0; }

    void set_sub_image(int x, int y, int w, int h, const void *data);
    void activate();
    int get_width() const;
    int get_height() const;

    static void deactivate();

private:
    GLuint handle;
    Format format;
    int width;
    int height;

    void create_texture(int w, int h, const void *data, bool clamp_to_edge);
};

#endif
