#ifndef _VBO_HPP_
#define _VBO_HPP_

#include "Shader.hpp"
#include <SDL2/SDL_opengl.h>

class VBO {
private:
    VBO(const VBO&);
    VBO& operator=(const VBO&);

public:
    VBO(int width, int height);
    VBO(int x, int y, int width, int height, bool center);
    ~VBO();
    void abandon() { vao = vbo = 0; }

    void set_vertex_location(Shader::ID vertex_location);
    void set_texuv_location(Shader::ID texuv_location);

    void render();

private:
    GLuint vao;
    GLuint vbo;
    Shader::ID vertex_location;
    Shader::ID texuv_location;

    void build(int x, int y, int width, int height, bool center);
};

#endif
