#include "ui/hud.h"

#include <cstdio>
#include <vector>

#include <glm/gtc/matrix_transform.hpp>

#include "render/shader_utils.h"
#include "stb_easy_font.h"

static const char* kHudVS = R"(
#version 450 core
layout(location=0) in vec2 aPos;
uniform mat4 uMVP;
void main(){ gl_Position = uMVP * vec4(aPos, 0.0, 1.0); }
)";

static const char* kHudFS = R"(
#version 450 core
out vec4 FragColor;
void main(){ FragColor = vec4(1.0,1.0,1.0,1.0); }
)";

bool Hud::ensureInit() const {
    return mProg != 0 && mVAO != 0 && mVBO != 0 && mLocMVP >= 0;
}

bool Hud::init() {
    shutdown(); // 允许重复 init：先清理旧资源

    mProg = createProgram(kHudVS, kHudFS);
    if (!mProg) {
        std::fprintf(stderr, "Hud::init failed: createProgram\n");
        return false;
    }

    mLocMVP = glGetUniformLocation(mProg, "uMVP");
    if (mLocMVP < 0) {
        std::fprintf(stderr, "Hud::init warning: uniform uMVP not found\n");
        // 仍继续，draw 时会 fail-safe
    }

    glGenVertexArrays(1, &mVAO);
    glGenBuffers(1, &mVBO);

    if (!mVAO || !mVBO) {
        std::fprintf(stderr, "Hud::init failed: glGen* returned 0\n");
        shutdown();
        return false;
    }
    return true;
}

void Hud::shutdown() {
    if (mVBO) { glDeleteBuffers(1, &mVBO); mVBO = 0; }
    if (mVAO) { glDeleteVertexArrays(1, &mVAO); mVAO = 0; }
    if (mProg) { glDeleteProgram(mProg); mProg = 0; }
    mLocMVP = -1;
    mProj = glm::mat4(1.0f);
    mW = mH = 0;
}

void Hud::begin(int w, int h) {
    mW = w; mH = h;
    // 你原来用的是 (0,w) (h,0) 让 y 轴向下
    mProj = glm::ortho(0.0f, float(w), float(h), 0.0f, -1.0f, 1.0f);
}

void Hud::drawRect(float x, float y, float w, float h) {
    if (!ensureInit() || mW <= 0 || mH <= 0) return;

    float vx[12] = {
        x,     y,
        x + w, y,
        x + w, y + h,
        x,     y,
        x + w, y + h,
        x,     y + h
    };

    glUseProgram(mProg);
    if (mLocMVP >= 0) glUniformMatrix4fv(mLocMVP, 1, GL_FALSE, &mProj[0][0]);

    glBindVertexArray(mVAO);
    glBindBuffer(GL_ARRAY_BUFFER, mVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vx), vx, GL_DYNAMIC_DRAW);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(float) * 2, (void*)0);

    glDisable(GL_DEPTH_TEST);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    glEnable(GL_DEPTH_TEST);

    glBindVertexArray(0);
    glUseProgram(0);
}

void Hud::drawText(float x, float y, const char* text) {
    if (!ensureInit() || mW <= 0 || mH <= 0) return;
    if (!text || !*text) return;

    static std::vector<stb_easy_font_vertex> vtx;
    vtx.clear();
    vtx.reserve(4096);

    char buffer[4096];
    int quads = stb_easy_font_print(x, y, (char*)text, nullptr, buffer, sizeof(buffer));

    auto* q = reinterpret_cast<stb_easy_font_vertex*>(buffer);
    for (int i = 0; i < quads; ++i) {
        auto v0 = q[i * 4 + 0];
        auto v1 = q[i * 4 + 1];
        auto v2 = q[i * 4 + 2];
        auto v3 = q[i * 4 + 3];
        vtx.push_back(v0); vtx.push_back(v1); vtx.push_back(v2);
        vtx.push_back(v0); vtx.push_back(v2); vtx.push_back(v3);
    }

    const int vertCount = (int)vtx.size();
    if (vertCount <= 0) return;

    glUseProgram(mProg);
    if (mLocMVP >= 0) glUniformMatrix4fv(mLocMVP, 1, GL_FALSE, &mProj[0][0]);

    glBindVertexArray(mVAO);
    glBindBuffer(GL_ARRAY_BUFFER, mVBO);
    glBufferData(GL_ARRAY_BUFFER, vertCount * sizeof(stb_easy_font_vertex), vtx.data(), GL_DYNAMIC_DRAW);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(stb_easy_font_vertex), (void*)0);

    glDisable(GL_DEPTH_TEST);
    glDrawArrays(GL_TRIANGLES, 0, vertCount);
    glEnable(GL_DEPTH_TEST);

    glBindVertexArray(0);
    glUseProgram(0);
}
