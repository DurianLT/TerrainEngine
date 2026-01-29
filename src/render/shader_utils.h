#pragma once
#include <glad/glad.h>

// 编译单个 shader（VS/FS），失败返回 0，并把错误打印到 stderr
GLuint createShader(GLenum type, const char* src);

// 链接 VS+FS 为 program，失败返回 0，并把错误打印到 stderr
GLuint createProgram(const char* vs, const char* fs);
