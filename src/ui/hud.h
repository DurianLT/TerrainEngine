#pragma once

#include <glad/glad.h>
#include <glm/glm.hpp>

struct Hud {
    bool init();                 // 依赖：已创建 OpenGL context + gladLoadGLLoader 完成
    void shutdown();

    void begin(int w, int h);    // 设置投影（每帧/每次窗口尺寸变化调用都行）
    void drawText(float x, float y, const char* text);
    void drawRect(float x, float y, float w, float h);

private:
    // 禁拷贝（避免重复释放 GL 资源）
    Hud(const Hud&) = delete;
    Hud& operator=(const Hud&) = delete;

public:
    Hud() = default;

private:
    struct stb_easy_font_vertex { float x, y, z; unsigned char c; unsigned char pad[3]; };

    GLuint mProg = 0;
    GLuint mVAO = 0;
    GLuint mVBO = 0;
    GLint  mLocMVP = -1;

    glm::mat4 mProj{ 1.0f };
    int mW = 0, mH = 0;

private:
    bool ensureInit() const;
};
