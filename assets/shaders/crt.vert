#version 330

layout (location = 0) in vec4 vertex;
layout (location = 1) in vec2 texuv;

out vec2 tex_coord;
out vec2 aspect;

void main() {
    aspect = vec2(2.0, 1.0);
    gl_Position = vertex;
    tex_coord = (vertex.xy + vec2(1.0)) / 2.0;
    tex_coord.y = 1.0 - tex_coord.y;
}
