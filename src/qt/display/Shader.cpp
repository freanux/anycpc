#include "Shader.hpp"

#include <cstring>
#include <iostream>

ShaderData::ShaderData() {
    memset(program_data, 0, sizeof(program_data));
}

void ShaderData::read_program(const DataReader& data, Program program) {
    delete_program(program);
    program_data[program] = new char[data.get_size() + 1];
    memset(program_data[program], 0, data.get_size() + 1);
    data.read(program_data[program], data.get_size());
}

const char *ShaderData::get_program(Program program) const {
    return program_data[program];
}

ShaderData::~ShaderData() {
    delete_program(ProgramVertex);
    delete_program(ProgramFragment);
}

void ShaderData::delete_program(Program program) {
    if (program_data[program]) {
        delete[] program_data[program];
        program_data[program]  = 0;
    }
}

Shader::Shader(const ShaderData& data) {
    char error[1024];

    const char *vc = data.get_program(ShaderData::ProgramVertex);
    const char *fc = data.get_program(ShaderData::ProgramFragment);
    if (!vc || !fc) {
        throw ShaderException("No program code found.");
    }

    // create program
    program_id = glCreateProgram();

    // compile vertex shader
    memset(error, 0, sizeof(error));
    vert_id = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource(vert_id, 1, &vc, 0);
    glCompileShader(vert_id);
    glGetShaderInfoLog(vert_id, sizeof(error) - 1, 0, error);
    if (strlen(error)) {
        glDeleteShader(vert_id);
        glDeleteProgram(program_id);
        throw ShaderException(error);
    }

    // compile fragment shader
    memset(error, 0, sizeof(error));
    frag_id = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(frag_id, 1, &fc, 0);
    glCompileShader(frag_id);
    glGetShaderInfoLog(frag_id, sizeof(error) - 1, 0, error);
    if (strlen(error)) {
        glDeleteShader(frag_id);
        glDeleteShader(vert_id);
        glDeleteProgram(program_id);
        throw ShaderException(error);
    }

    // attach and link shaders to program
    glAttachShader(program_id, vert_id);
    glAttachShader(program_id, frag_id);
    glLinkProgram(program_id);

    GLint linked = GL_FALSE;
    glGetProgramiv(program_id, GL_LINK_STATUS, &linked);
    if (linked != GL_TRUE) {
        memset(error, 0, sizeof(error));
        glGetProgramInfoLog(program_id, sizeof(error) - 1, 0, error);
        glDeleteShader(frag_id);
        glDeleteShader(vert_id);
        glDeleteProgram(program_id);
        throw ShaderException(strlen(error) ? error : "Shader program linking failed.");
    }
}

Shader::~Shader() {
    if (!program_id) return;
    glDeleteShader(frag_id);
    glDeleteShader(vert_id);
    glDeleteProgram(program_id);
}

Shader::ID Shader::get_location(const std::string& name) {
    ID id = glGetUniformLocation(program_id, name.c_str());
    if (id < 0) {
        std::cout << "*** WARNING ***: " << ": uniform location '" << name << "' not found." << std::endl;
    }

    return id;
}

Shader::ID Shader::get_attrib_location(const std::string& name) {
    ID id = glGetAttribLocation(program_id, name.c_str());
    if (id < 0) {
        std::cout << "*** WARNING ***: " << ": attrib location '" << name << "' not found." << std::endl;
    }

    return id;
}

void Shader::set_value(ID location, bool value) {
    glUniform1i(location, value ? GL_TRUE : GL_FALSE);
}

void Shader::set_value(ID location, int value) {
    glUniform1i(location, value);
}

void Shader::set_value(ID location, float value) {
    glUniform1f(location, value);
}

void Shader::set_value(ID location, float v1, float v2) {
    glUniform2f(location, v1, v2);
}

void Shader::set_value(ID location, float v1, float v2, float v3) {
    glUniform3f(location, v1, v2, v3);
}

void Shader::set_value(ID location, float v1, float v2, float v3, float v4) {
    glUniform4f(location, v1, v2, v3, v4);
}

void Shader::set_value(ID location, size_t sz, int *value) {
    glUniform1iv(location, static_cast<GLsizei>(sz), value);
}

void Shader::set_value(ID location, size_t sz, float *value) {
    glUniform1fv(location, static_cast<GLsizei>(sz), value);
}

void Shader::set_value(ID location, float *value) {
    glUniformMatrix4fv(location, 1, GL_FALSE, value);
}

void Shader::activate() {
    glUseProgram(program_id);
}

void Shader::deactivate() {
    glUseProgram(0);
}
