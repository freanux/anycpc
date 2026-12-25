#include "Texture.hpp"

Texture::Texture(int w, int h, Format format, const void *data, bool clamp_to_edge)
    : handle(0), format(format), width(w), height(h)
{
    create_texture(w, h, data, clamp_to_edge);
}
Texture::Texture(int w, int h, const void *data)
    : handle(0), format(FormatRGB), width(w), height(h)
{
    create_texture(w, h, data, false);
}

Texture::Texture(int w, int h)
    : handle(0), format(FormatRGB), width(w), height(h)
{
    create_texture(w, h, 0, false);
}

Texture::~Texture() {
    if (handle) glDeleteTextures(1, &handle);
}

void Texture::set_sub_image(int x, int y, int w, int h, const void *data) {
    activate();
    glTexSubImage2D(GL_TEXTURE_2D, 0, x, y, w, h, static_cast<GLenum>(format), GL_UNSIGNED_BYTE, data);
}

void Texture::activate() {
    glBindTexture(GL_TEXTURE_2D, handle);
}

int Texture::get_width() const {
    return width;
}

int Texture::get_height() const {
    return height;
}

void Texture::deactivate() {
    glBindTexture(GL_TEXTURE_2D, 0);
}

void Texture::create_texture(int w, int h, const void *data, bool clamp_to_edge) {
    glGenTextures(1, &handle);
    activate();
    if (clamp_to_edge) {
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    }
    //glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    //glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexImage2D(GL_TEXTURE_2D, 0, static_cast<GLint>(format), w, h, 0, static_cast<GLenum>(format), GL_UNSIGNED_BYTE, data);
}
