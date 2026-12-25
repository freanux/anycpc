#ifndef _SHADER_HPP_
#define _SHADER_HPP_

#include "Exception.hpp"
#include "DataReader.hpp"
#include <SDL2/SDL_opengl.h>

class ShaderException : public Exception {
public:
    ShaderException(const char *msg) : Exception(msg) { }
    ShaderException(const std::string& msg) : Exception(msg) { }
};

class ShaderData {
private:
    ShaderData(const ShaderData&);
    ShaderData& operator=(const ShaderData&);

public:
    enum Program {
        ProgramVertex = 0,
        ProgramFragment
    };

    ShaderData();
    ~ShaderData();

    void read_program(const DataReader& data, Program program);
    const char *get_program(Program program) const;

private:
    char *program_data[2];

    void delete_program(Program program);
};

class Shader {
private:
    Shader(const Shader&);
    Shader& operator=(const Shader&);

public:
    typedef GLint ID;

    Shader(const ShaderData& data);
    ~Shader();
    void abandon() { program_id = 0; }

    ID get_location(const std::string& name);
    ID get_attrib_location(const std::string& name);
    void set_value(ID location, bool value);
    void set_value(ID location, int value);
    void set_value(ID location, float value);
    void set_value(ID location, float v1, float v2);
    void set_value(ID location, float v1, float v2, float v3);
    void set_value(ID location, float v1, float v2, float v3, float v4);
    void set_value(ID location, size_t sz, int *value);
    void set_value(ID location, size_t sz, float *value);
    void set_value(ID location, float *value);
    void activate();
    void deactivate();

private:
    GLuint program_id;
    GLuint vert_id;
    GLuint frag_id;
};

#endif
