#include "shader_utils.h"

#include <cstdio>
#include <string>

GLuint createShader(GLenum type, const char* src) {
    GLuint sh = glCreateShader(type);
    glShaderSource(sh, 1, &src, nullptr);
    glCompileShader(sh);

    GLint ok = GL_FALSE;
    glGetShaderiv(sh, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        GLint len = 0;
        glGetShaderiv(sh, GL_INFO_LOG_LENGTH, &len);

        std::string log;
        log.resize((len > 0) ? len : 1);

        glGetShaderInfoLog(sh, len, nullptr, log.data());
        std::fprintf(stderr, "Shader compile error: %s\n%s\n",
            (type == GL_VERTEX_SHADER ? "VS" : "FS"), log.c_str());

        glDeleteShader(sh);
        return 0;
    }
    return sh;
}

GLuint createProgram(const char* vs, const char* fs) {
    GLuint v = createShader(GL_VERTEX_SHADER, vs);
    GLuint f = createShader(GL_FRAGMENT_SHADER, fs);
    if (!v || !f) {
        if (v) glDeleteShader(v);
        if (f) glDeleteShader(f);
        return 0;
    }

    GLuint p = glCreateProgram();
    glAttachShader(p, v);
    glAttachShader(p, f);
    glLinkProgram(p);

    glDeleteShader(v);
    glDeleteShader(f);

    GLint ok = GL_FALSE;
    glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) {
        GLint len = 0;
        glGetProgramiv(p, GL_INFO_LOG_LENGTH, &len);

        std::string log;
        log.resize((len > 0) ? len : 1);

        glGetProgramInfoLog(p, len, nullptr, log.data());
        std::fprintf(stderr, "Program link error: %s\n", log.c_str());

        glDeleteProgram(p);
        return 0;
    }
    return p;
}
