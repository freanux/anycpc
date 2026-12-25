#include "VBO.hpp"

static const int VertexCount = 3;
static const int TexUVCount = 2;
static const int Stride = (VertexCount + TexUVCount);
static const size_t StrideSize = Stride * sizeof(float);
static const void *VertexOffset = reinterpret_cast<void *>((0) * sizeof(float));
static const void *TexUVOffset = reinterpret_cast<void *>((0 + VertexCount) * sizeof(float));

VBO::VBO(int width, int height)
    : vao(0), vbo(0), vertex_location(0), texuv_location(1)
{
    build(0, 0, width, height, false);
}

VBO::VBO(int x, int y, int width, int height, bool center)
    : vao(0), vbo(0), vertex_location(0), texuv_location(1)
{
    build(x, y, width, height, center);
}

VBO::~VBO() {
    if (vbo) glDeleteBuffers(1, &vbo);
    if (vao) glDeleteVertexArrays(1, &vao);
}

void VBO::set_vertex_location(Shader::ID vertex_location) {
    this->vertex_location = vertex_location;
}

void VBO::set_texuv_location(Shader::ID texuv_location) {
    this->texuv_location = texuv_location;
}

void VBO::render() {
    glBindVertexArray(vao);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    glBindVertexArray(0);
}

void VBO::build(int x, int y, int width, int height, bool center) {
    float fx, fy;
    float fwm, fwp;
    float fhm, fhp;

    if (center) {
        fx = static_cast<float>(x);
        fy = static_cast<float>(y);
        fwm = static_cast<float>(width) / 2.0f;
        fwp = fwm;
        fhm = static_cast<float>(height) / 2.0f;
        fhp = fhm;
    } else {
        fx = static_cast<float>(x);
        fy = static_cast<float>(y);
        fwm = 0.0f;
        fwp = static_cast<float>(width);
        fhm = 0.0f;
        fhp = static_cast<float>(height);
    }

    // x, y, z, s, t
    // note that s and t are flipped vertically!
    float f[48] = {
        fx - fwm, fy + fhp, 0.0f, 0.0f, 0.0f,
        fx - fwm, fy - fhm, 0.0f, 0.0f, 1.0f,
        fx + fwp, fy - fhm, 0.0f, 1.0f, 1.0f,

        fx - fwm, fy + fhp, 0.0f, 0.0f, 0.0f,
        fx + fwp, fy - fhm, 0.0f, 1.0f, 1.0f,
        fx + fwp, fy + fhp, 0.0f, 1.0f, 0.0f
    };

    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, 6 * StrideSize, f, GL_STATIC_DRAW);
    glEnableVertexAttribArray(vertex_location);
    glVertexAttribPointer(vertex_location, VertexCount, GL_FLOAT, GL_FALSE, StrideSize, VertexOffset);
    glEnableVertexAttribArray(texuv_location);
    glVertexAttribPointer(texuv_location, TexUVCount, GL_FLOAT, GL_FALSE, StrideSize, TexUVOffset);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);
}
