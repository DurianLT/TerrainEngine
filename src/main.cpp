// 最小可运行：GLFW + GLAD + OpenGL 4.5 Core + FPS相机 + 参考坐标轴 + HUD
// Controls: W/A/S/D 平移，Space/Ctrl 上下，按住右键 + 鼠标移动 旋转视角，Esc 退出

#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <string>
#include <vector>
#include <memory>

#include "stb_easy_font.h"

// === 如果你已经有 voxel_terrain，请保持为 1；否则改为 0 暂时禁用 ===
#define ENABLE_VOXEL 1

#if ENABLE_VOXEL
#include "voxel_terrain.h"
#endif

// -------------------- 简单 FPS 相机 --------------------
struct Camera {
    glm::vec3 position{ 0.0f, 1.5f, 4.0f };
    float yaw = -90.0f; // 朝 -Z
    float pitch = 0.0f;
    float fov = 60.0f;
    float moveSpeed = 5.0f;
    float mouseSens = 0.12f;

    glm::vec3 getFront() const {
        float cy = cosf(glm::radians(yaw));
        float sy = sinf(glm::radians(yaw));
        float cp = cosf(glm::radians(pitch));
        float sp = sinf(glm::radians(pitch));
        return glm::normalize(glm::vec3(cy * cp, sp, sy * cp));
    }
    glm::mat4 getView() const {
        glm::vec3 front = getFront();
        return glm::lookAt(position, position + front, glm::vec3(0, 1, 0));
    }
    glm::mat4 getProj(float aspect) const {
        return glm::perspective(glm::radians(fov), aspect, 0.1f, 200.0f);
    }
};

// -------------------- 全局状态 --------------------
static int   gWinWidth = 1280, gWinHeight = 720;
static bool  gRMB = false;
static double gLastX = 0.0, gLastY = 0.0;
static double gLastTime = 0.0;
static float  gDeltaTime = 0.0f;
static Camera gCam;

// -------------------- 着色器工具 --------------------
static GLuint createShader(GLenum type, const char* src) {
    GLuint sh = glCreateShader(type);
    glShaderSource(sh, 1, &src, nullptr);
    glCompileShader(sh);
    GLint ok = GL_FALSE;
    glGetShaderiv(sh, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        GLint len = 0; glGetShaderiv(sh, GL_INFO_LOG_LENGTH, &len);
        std::string log(len, '\0');
        glGetShaderInfoLog(sh, len, nullptr, log.data());
        fprintf(stderr, "Shader compile error: %s\n", log.c_str());
        glDeleteShader(sh);
        return 0;
    }
    return sh;
}
static GLuint createProgram(const char* vs, const char* fs) {
    GLuint v = createShader(GL_VERTEX_SHADER, vs);
    GLuint f = createShader(GL_FRAGMENT_SHADER, fs);
    if (!v || !f) { glDeleteShader(v); glDeleteShader(f); return 0; }
    GLuint p = glCreateProgram();
    glAttachShader(p, v);
    glAttachShader(p, f);
    glLinkProgram(p);
    glDeleteShader(v);
    glDeleteShader(f);
    GLint ok = GL_FALSE;
    glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) {
        GLint len = 0; glGetProgramiv(p, GL_INFO_LOG_LENGTH, &len);
        std::string log(len, '\0');
        glGetProgramInfoLog(p, len, nullptr, log.data());
        fprintf(stderr, "Program link error: %s\n", log.c_str());
        glDeleteProgram(p);
        return 0;
    }
    return p;
}

// -------------------- 参考坐标轴着色器 --------------------
static const char* kVS = R"(
#version 450 core
layout(location=0) in vec3 aPos;
layout(location=1) in vec3 aColor;
uniform mat4 uMVP;
out vec3 vColor;
void main(){
    vColor = aColor;
    gl_Position = uMVP * vec4(aPos, 1.0);
}
)";
static const char* kFS = R"(
#version 450 core
in vec3 vColor;
out vec4 FragColor;
void main(){
    FragColor = vec4(vColor, 1.0);
}
)";

// -------------------- HUD（stb_easy_font） --------------------
struct stb_easy_font_vertex { float x, y, z; unsigned char c; unsigned char pad[3]; };

static GLuint gHudProg = 0, gHudVAO = 0, gHudVBO = 0;
static GLint  gHudLocMVP = -1;

static const char* kHudVS = R"(
#version 450 core
layout(location=0) in vec2 aPos;
uniform mat4 uMVP;
void main(){
    gl_Position = uMVP * vec4(aPos, 0.0, 1.0);
}
)";
static const char* kHudFS = R"(
#version 450 core
out vec4 FragColor;
void main(){ FragColor = vec4(1.0,1.0,1.0,1.0); }
)";

static void initHUD() {
    gHudProg = createProgram(kHudVS, kHudFS);
    gHudLocMVP = glGetUniformLocation(gHudProg, "uMVP");
    glGenVertexArrays(1, &gHudVAO);
    glGenBuffers(1, &gHudVBO);
}

static void drawText(float x, float y, const char* text, float screenW, float screenH) {
    if (!text || !*text) return;

    // 生成 2D 文本顶点（屏幕像素坐标）
    char buffer[4096];
    int quads = stb_easy_font_print(x, y, (char*)text, nullptr, buffer, sizeof(buffer));
    // 每个四边形 4 顶点（stb_easy_font 顶点是 3D，z=0）
    int vertCount = quads * 4;

    // 建立正交投影：像素 -> NDC
    glm::mat4 P = glm::ortho(0.0f, screenW, screenH, 0.0f, -1.0f, 1.0f);

    glUseProgram(gHudProg);
    glUniformMatrix4fv(gHudLocMVP, 1, GL_FALSE, &P[0][0]);

    glBindVertexArray(gHudVAO);
    glBindBuffer(GL_ARRAY_BUFFER, gHudVBO);
    glBufferData(GL_ARRAY_BUFFER, vertCount * sizeof(stb_easy_font_vertex), buffer, GL_DYNAMIC_DRAW);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(stb_easy_font_vertex), (void*)0);

    glDisable(GL_DEPTH_TEST);
    glDrawArrays(GL_QUADS, 0, vertCount);
    glEnable(GL_DEPTH_TEST);

    glBindVertexArray(0);
    glUseProgram(0);
}

// -------------------- 坐标轴/体素 Mesh 资源 --------------------
static float kAxis[] = {
    // pos                 // color
     0.f, 0.f, 0.f,       1.f, 0.f, 0.f,
     1.f, 0.f, 0.f,       1.f, 0.f, 0.f,

     0.f, 0.f, 0.f,       0.f, 1.f, 0.f,
     0.f, 1.f, 0.f,       0.f, 1.f, 0.f,

     0.f, 0.f, 0.f,       0.f, 0.f, 1.f,
     0.f, 0.f, 1.f,       0.f, 0.f, 1.f,
};

static GLuint gAxisVAO = 0, gAxisVBO = 0, gProg = 0, gLocMVP = -1;

static GLuint gVoxelVAO = 0, gVoxelVBO = 0;
static GLsizei gVoxelVertexCount = 0;
static std::size_t gVoxelVisibleFaces = 0;
static std::size_t gVoxelSolidCount = 0;
static std::unique_ptr<VoxelChunk> gDemoChunk;

static void initAxis() {
    glGenVertexArrays(1, &gAxisVAO);
    glGenBuffers(1, &gAxisVBO);
    glBindVertexArray(gAxisVAO);
    glBindBuffer(GL_ARRAY_BUFFER, gAxisVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(kAxis), kAxis, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(float) * 6, (void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(float) * 6, (void*)(sizeof(float) * 3));
    glBindVertexArray(0);

    gProg = createProgram(kVS, kFS);
    gLocMVP = glGetUniformLocation(gProg, "uMVP");
}

#if ENABLE_VOXEL
static void initVoxelDemo() {
    gDemoChunk = std::make_unique<VoxelChunk>(createDemoChunk());
    VoxelMesh mesh = buildVoxelMesh(*gDemoChunk, defaultChunkOrigin(*gDemoChunk));

    gVoxelVertexCount = static_cast<GLsizei>(mesh.vertexCount);
    gVoxelVisibleFaces = mesh.faceCount;
    gVoxelSolidCount = mesh.solidVoxelCount;

    glGenVertexArrays(1, &gVoxelVAO);
    glGenBuffers(1, &gVoxelVBO);
    glBindVertexArray(gVoxelVAO);
    glBindBuffer(GL_ARRAY_BUFFER, gVoxelVBO);

    GLsizeiptr bufferSize = static_cast<GLsizeiptr>(mesh.vertexData.size() * sizeof(float));
    glBufferData(GL_ARRAY_BUFFER, bufferSize,
        mesh.vertexData.empty() ? nullptr : mesh.vertexData.data(),
        GL_STATIC_DRAW);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(float) * 6, (void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(float) * 6, (void*)(sizeof(float) * 3));

    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}
#endif

// -------------------- 回调与输入 --------------------
static void framebuffer_size_callback(GLFWwindow*, int w, int h) {
    gWinWidth = w; gWinHeight = h;
    glViewport(0, 0, w, h);
}
static void mouse_button_callback(GLFWwindow* win, int button, int action, int /*mods*/) {
    if (button == GLFW_MOUSE_BUTTON_RIGHT) {
        if (action == GLFW_PRESS) {
            gRMB = true;
            glfwGetCursorPos(win, &gLastX, &gLastY);
            glfwSetInputMode(win, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
        }
        else if (action == GLFW_RELEASE) {
            gRMB = false;
            glfwSetInputMode(win, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
        }
    }
}
static void cursor_pos_callback(GLFWwindow* win, double x, double y) {
    (void)win;
    if (!gRMB) { gLastX = x; gLastY = y; return; }
    double dx = x - gLastX;
    double dy = y - gLastY;
    gLastX = x; gLastY = y;

    gCam.yaw += static_cast<float>(dx) * gCam.mouseSens;
    gCam.pitch -= static_cast<float>(dy) * gCam.mouseSens;
    gCam.pitch = glm::clamp(gCam.pitch, -89.0f, 89.0f);
}
static void processCameraInput(GLFWwindow* win, float dt) {
    float speed = gCam.moveSpeed;
    if (glfwGetKey(win, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS) speed *= 2.0f;

    glm::vec3 front = gCam.getFront();
    glm::vec3 right = glm::normalize(glm::cross(front, glm::vec3(0, 1, 0)));

    if (glfwGetKey(win, GLFW_KEY_W) == GLFW_PRESS) gCam.position += front * speed * dt;
    if (glfwGetKey(win, GLFW_KEY_S) == GLFW_PRESS) gCam.position -= front * speed * dt;
    if (glfwGetKey(win, GLFW_KEY_A) == GLFW_PRESS) gCam.position -= right * speed * dt;
    if (glfwGetKey(win, GLFW_KEY_D) == GLFW_PRESS) gCam.position += right * speed * dt;
    if (glfwGetKey(win, GLFW_KEY_SPACE) == GLFW_PRESS) gCam.position.y += speed * dt;
    if (glfwGetKey(win, GLFW_KEY_LEFT_CONTROL) == GLFW_PRESS) gCam.position.y -= speed * dt;
}

// -------------------- 入口 --------------------
int main() {
    if (!glfwInit()) return -1;

    // 4.5 Core Profile
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 5);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

#if defined(__APPLE__)
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
#endif

    GLFWwindow* window = glfwCreateWindow(gWinWidth, gWinHeight, "Terrain Engine - Minimal", nullptr, nullptr);
    if (!window) { glfwTerminate(); return -1; }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    // 正确的 GLAD 初始化方式（vcpkg 的 GLAD）
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        fprintf(stderr, "Failed to initialize GLAD via glfwGetProcAddress\n");
        glfwDestroyWindow(window);
        glfwTerminate();
        return -1;
    }

    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);
    glfwSetMouseButtonCallback(window, mouse_button_callback);
    glfwSetCursorPosCallback(window, cursor_pos_callback);

    glViewport(0, 0, gWinWidth, gWinHeight);
    glEnable(GL_DEPTH_TEST);

    // 资源
    initAxis();
    initHUD();
#if ENABLE_VOXEL
    initVoxelDemo();
#endif

    gLastTime = glfwGetTime();

    while (!glfwWindowShouldClose(window)) {
        if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
            glfwSetWindowShouldClose(window, GLFW_TRUE);

        double now = glfwGetTime();
        gDeltaTime = static_cast<float>(now - gLastTime);
        gLastTime = now;

        glfwPollEvents();
        processCameraInput(window, gDeltaTime);

        glClearColor(0.08f, 0.10f, 0.12f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        glm::mat4 M = glm::mat4(1.0f);
        glm::mat4 V = gCam.getView();
        float aspect = (gWinWidth > 0 && gWinHeight > 0)
            ? float(gWinWidth) / float(gWinHeight) : 16.f / 9.f;
        glm::mat4 P = gCam.getProj(aspect);
        glm::mat4 MVP = P * V * M;

        glUseProgram(gProg);
        glUniformMatrix4fv(gLocMVP, 1, GL_FALSE, &MVP[0][0]);

#if ENABLE_VOXEL
        if (gVoxelVAO != 0 && gVoxelVertexCount > 0) {
            glBindVertexArray(gVoxelVAO);
            glDrawArrays(GL_TRIANGLES, 0, gVoxelVertexCount);
            glBindVertexArray(0);
        }
#endif

        glBindVertexArray(gAxisVAO);
        glDrawArrays(GL_LINES, 0, 6);
        glBindVertexArray(0);

        char line1[128], line2[128], line3[128];
        float fps = (gDeltaTime > 0.0f) ? (1.0f / gDeltaTime) : 0.0f;
        std::snprintf(line1, sizeof(line1), "FPS: %.1f   dt: %.3f ms", fps, gDeltaTime * 1000.0f);
        std::snprintf(line2, sizeof(line2), "Cam Pos: (%.2f, %.2f, %.2f)  Yaw: %.1f  Pitch: %.1f",
            gCam.position.x, gCam.position.y, gCam.position.z, gCam.yaw, gCam.pitch);
#if ENABLE_VOXEL
        std::snprintf(line3, sizeof(line3), "Voxel Mesh: %zu solids  %zu faces  %zu verts",
            gVoxelSolidCount, gVoxelVisibleFaces, static_cast<std::size_t>(gVoxelVertexCount));
#else
        std::snprintf(line3, sizeof(line3), "Voxel Mesh: (disabled)");
#endif

        drawText(10.0f, 10.0f, line1, (float)gWinWidth, (float)gWinHeight);
        drawText(10.0f, 28.0f, line2, (float)gWinWidth, (float)gWinHeight);
        drawText(10.0f, 46.0f, line3, (float)gWinWidth, (float)gWinHeight);

        glfwSwapBuffers(window);
    }

    // 资源清理
#if ENABLE_VOXEL
    glDeleteVertexArrays(1, &gVoxelVAO);
    glDeleteBuffers(1, &gVoxelVBO);
    gDemoChunk.reset();
#endif
    glDeleteProgram(gProg);
    glDeleteVertexArrays(1, &gAxisVAO);
    glDeleteBuffers(1, &gAxisVBO);

    glDeleteProgram(gHudProg);
    glDeleteBuffers(1, &gHudVBO);
    glDeleteVertexArrays(1, &gHudVAO);

    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
