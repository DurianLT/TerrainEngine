#include "gl_program.h"
#include <vector>

static bool compileShader(GLuint& out, GLenum stage, const char* src, std::string* err) {
    out = glCreateShader(stage);
    glShaderSource(out, 1, &src, nullptr);
    glCompileShader(out);

    GLint ok = 0;
    glGetShaderiv(out, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        GLint len = 0;
        glGetShaderiv(out, GL_INFO_LOG_LENGTH, &len);
        std::vector<char> log(size_t(len > 1 ? len : 1));
        glGetShaderInfoLog(out, len, nullptr, log.data());

        if (err) *err = std::string("shader compile failed: ") + log.data();
        glDeleteShader(out);
        out = 0;
        return false;
    }
    return true;
}

bool GLProgram::buildFromSource(const char* vsSrc, const char* fsSrc, std::string* err) {
    destroy();

    GLuint vs = 0, fs = 0;
    if (!compileShader(vs, GL_VERTEX_SHADER, vsSrc, err)) return false;
    if (!compileShader(fs, GL_FRAGMENT_SHADER, fsSrc, err)) { glDeleteShader(vs); return false; }

    prog = glCreateProgram();
    glAttachShader(prog, vs);
    glAttachShader(prog, fs);
    glLinkProgram(prog);

    glDeleteShader(vs);
    glDeleteShader(fs);

    GLint ok = 0;
    glGetProgramiv(prog, GL_LINK_STATUS, &ok);
    if (!ok) {
        GLint len = 0;
        glGetProgramiv(prog, GL_INFO_LOG_LENGTH, &len);
        std::vector<char> log(size_t(len > 1 ? len : 1));
        glGetProgramInfoLog(prog, len, nullptr, log.data());

        if (err) *err = std::string("program link failed: ") + log.data();
        destroy();
        return false;
    }
    return true;
}

void GLProgram::destroy() {
    if (prog) {
        glDeleteProgram(prog);
        prog = 0;
    }
}
