#pragma once
#include <string>
#include <glad/glad.h>

struct GLProgram {
    GLuint prog = 0;

    bool buildFromSource(const char* vsSrc, const char* fsSrc, std::string* err = nullptr);
    void destroy();

    GLint uniform(const char* name) const { return glGetUniformLocation(prog, name); }
    void use() const { glUseProgram(prog); }
};
