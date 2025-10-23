// 最小可运行：GLFW + GLAD + OpenGL 4.5 Core + FPS相机 + 参考坐标轴
// Controls: W/A/S/D 平移，Space/Ctrl 上下，按住右键 + 鼠标移动 旋转视角，Esc 退出

#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <memory>
#include <string>
#include <vector>

#include "stb_easy_font.h"
#include "voxel_terrain.h"

struct stb_easy_font_vertex { float x, y, z; unsigned char c; unsigned char pad[3]; };

// 在 main.cpp 里添加一个小工具：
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
void main(){ FragColor = vec4(1.0,1.0,1.0,1.0); } // 白色字体
)";

static GLuint createShader(GLenum type, const char* src) {
    GLuint sh = glCreateShader(type);
    glShaderSource(sh, 1, &src, nullptr);
    glCompileShader(sh);
    GLint ok = 0;
    glGetShaderiv(sh, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        GLint len = 0; glGetShaderiv(sh, GL_INFO_LOG_LENGTH, &len);
        std::string log(len, '\0');
        glGetShaderInfoLog(sh, len, nullptr, log.data());
        fprintf(stderr, "Shader compile error:\n%s\n", log.c_str());
        exit(1);
    }
    return sh;
}

static GLuint createProgram(const char* vs, const char* fs) {
    GLuint v = createShader(GL_VERTEX_SHADER, vs);
    GLuint f = createShader(GL_FRAGMENT_SHADER, fs);
    GLuint p = glCreateProgram();
    glAttachShader(p, v);
    glAttachShader(p, f);
    glLinkProgram(p);
    glDeleteShader(v);
    glDeleteShader(f);
    GLint ok = 0; glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) {
        GLint len = 0; glGetProgramiv(p, GL_INFO_LOG_LENGTH, &len);
        std::string log(len, '\0');
        glGetProgramInfoLog(p, len, nullptr, log.data());
        fprintf(stderr, "Program link error:\n%s\n", log.c_str());
        exit(1);
    }
    return p;
}

static void initHUD() {                     // NEW
    gHudProg = createProgram(kHudVS, kHudFS);
    gHudLocMVP = glGetUniformLocation(gHudProg, "uMVP");
    glGenVertexArrays(1, &gHudVAO);
    glGenBuffers(1, &gHudVBO);
}

// 将像素坐标直接映射到 NDC，左上(0,0)，右下(w,h)
static glm::mat4 ortho2D(float w, float h) {
    // glm::ortho(left, right, bottom, top)
    // bottom > top 可以实现“Y 轴向下”
    return glm::ortho(0.0f, w, h, 0.0f);
}

// 在屏幕像素坐标(x,y)处绘制文本（左上为(0,0)）  // NEW
static void drawText(float x, float y, const char* text, float screenW, float screenH) {
    // 1) 生成字体的四边形顶点数据（stb 自带格式）
    char buffer[100000]; // 官方示例用 char[]，不是 float[]
    int num_quads = stb_easy_font_print(x, y, (char*)text, NULL, buffer, sizeof(buffer));

    // 2) 将每个四边形(4顶点)拆成两个三角形(6顶点)，只保留 xy 坐标
    auto* verts = reinterpret_cast<stb_easy_font_vertex*>(buffer);
    std::vector<float> triXY;
    triXY.reserve(num_quads * 6 * 2); // 6 顶点 * 2分量(x,y)

    for (int i = 0; i < num_quads; ++i) {
        const stb_easy_font_vertex& v0 = verts[i * 4 + 0];
        const stb_easy_font_vertex& v1 = verts[i * 4 + 1];
        const stb_easy_font_vertex& v2 = verts[i * 4 + 2];
        const stb_easy_font_vertex& v3 = verts[i * 4 + 3];
        // 三角形1: v0, v1, v2
        triXY.push_back(v0.x); triXY.push_back(v0.y);
        triXY.push_back(v1.x); triXY.push_back(v1.y);
        triXY.push_back(v2.x); triXY.push_back(v2.y);
        // 三角形2: v0, v2, v3
        triXY.push_back(v0.x); triXY.push_back(v0.y);
        triXY.push_back(v2.x); triXY.push_back(v2.y);
        triXY.push_back(v3.x); triXY.push_back(v3.y);
    }

    // 3) 设置着色器与投影矩阵（像素正交）
    glUseProgram(gHudProg);
    glm::mat4 mvp = ortho2D(screenW, screenH);
    glUniformMatrix4fv(gHudLocMVP, 1, GL_FALSE, &mvp[0][0]);

    // 4) 上传顶点并绘制
    glBindVertexArray(gHudVAO);
    glBindBuffer(GL_ARRAY_BUFFER, gHudVBO);
    glBufferData(GL_ARRAY_BUFFER, triXY.size() * sizeof(float), triXY.data(), GL_DYNAMIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(float) * 2, (void*)0);

    // HUD 状态：关闭深度、开启 alpha 混合
    GLboolean depthWas = glIsEnabled(GL_DEPTH_TEST);
    GLboolean blendWas = glIsEnabled(GL_BLEND);
    if (depthWas) glDisable(GL_DEPTH_TEST);
    if (!blendWas) glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)(triXY.size() / 2));

    // 恢复状态
    if (!blendWas) glDisable(GL_BLEND);
    if (depthWas) glEnable(GL_DEPTH_TEST);

    glBindVertexArray(0);
}



// -------------------- 窗口参数 --------------------
static int gWinWidth = 1280;
static int gWinHeight = 720;

// -------------------- 相机（右手系，Y向上） --------------------
struct Camera {
    glm::vec3 position{ 0.0f, 1.6f, 5.0f };  // 初始位置（人眼高度约 1.6m）
    float yaw = -90.0f;                  // 朝 -Z，看向前方
    float pitch = 0.0f;
    float fov = 60.0f;                   // 60°
    float nearZ = 0.1f;
    float farZ = 500.0f;

    float moveSpeed = 5.0f;                // m/s
    float mouseSensitivity = 0.12f;        // 度/像素

    glm::mat4 getView() const {
        glm::vec3 front = getFront();
        return glm::lookAt(position, position + front, glm::vec3(0, 1, 0));
    }
    glm::mat4 getProj(float aspect) const {
        return glm::perspective(glm::radians(fov), aspect, nearZ, farZ);
    }
    glm::vec3 getFront() const {
        float cy = cosf(glm::radians(yaw));
        float sy = sinf(glm::radians(yaw));
        float cp = cosf(glm::radians(pitch));
        float sp = sinf(glm::radians(pitch));
        glm::vec3 front{ cy * cp, sp, sy * cp };     // 右手系，Y 向上
        return glm::normalize(front);
    }
    glm::vec3 getRight() const {
        return glm::normalize(glm::cross(getFront(), glm::vec3(0, 1, 0)));
    }
    glm::vec3 getUp() const {
        return glm::normalize(glm::cross(getRight(), getFront()));
    }
};
static Camera gCam;

// -------------------- 输入状态 --------------------
static bool gRMB = false;                 // 右键是否按下（捕获鼠标）
static double gLastX = 0.0, gLastY = 0.0; // 上一帧鼠标位置（屏幕坐标）

// -------------------- 时间管理 --------------------
static double gLastTime = 0.0;
static float  gDeltaTime = 0.0f;

// -------------------- 着色器（最简） --------------------
static const char* kVS = R"(
#version 450 core
layout(location=0) in vec3 aPos;
layout(location=1) in vec3 aColor;

uniform mat4 uMVP;

out vec3 vColor;
void main() {
    vColor = aColor;
    gl_Position = uMVP * vec4(aPos, 1.0);
}
)";

static const char* kFS = R"(
#version 450 core
in vec3 vColor;
out vec4 FragColor;
void main() {
    FragColor = vec4(vColor, 1.0);
}
)";

// -------------------- 参考坐标轴（线段） --------------------
// X(红), Y(绿), Z(蓝)
static float kAxis[] = {
    // pos                // color
     0.f, 0.f, 0.f,      1.f, 0.f, 0.f,   // X
     1.f, 0.f, 0.f,      1.f, 0.f, 0.f,

     0.f, 0.f, 0.f,      0.f, 1.f, 0.f,   // Y
     0.f, 1.f, 0.f,      0.f, 1.f, 0.f,

     0.f, 0.f, 0.f,      0.f, 0.f, 1.f,   // Z
     0.f, 0.f, 1.f,      0.f, 0.f, 1.f,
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
    glEnableVertexAttribArray(0); // pos
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(float) * 6, (void*)0);
    glEnableVertexAttribArray(1); // color
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(float) * 6, (void*)(sizeof(float) * 3));
    glBindVertexArray(0);

    gProg = createProgram(kVS, kFS);
    gLocMVP = glGetUniformLocation(gProg, "uMVP");
}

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

// -------------------- GLFW 回调 --------------------
static void framebuffer_size_callback(GLFWwindow*, int w, int h) {
    gWinWidth = w; gWinHeight = h;
    glViewport(0, 0, w, h);
}

static void mouse_button_callback(GLFWwindow* win, int button, int action, int /*mods*/) {
    if (button == GLFW_MOUSE_BUTTON_RIGHT) {
        if (action == GLFW_PRESS) {
            gRMB = true;
            glfwGetCursorPos(win, &gLastX, &gLastY);
            glfwSetInputMode(win, GLFW_CURSOR, GLFW_CURSOR_DISABLED); // 捕获鼠标
        }
        else if (action == GLFW_RELEASE) {
            gRMB = false;
            glfwSetInputMode(win, GLFW_CURSOR, GLFW_CURSOR_NORMAL);   // 释放鼠标
        }
    }
}

static void processCameraInput(GLFWwindow* win, float dt) {
    float speed = gCam.moveSpeed;
    if (glfwGetKey(win, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS) speed *= 2.0f;

    glm::vec3 front = gCam.getFront();
    glm::vec3 right = gCam.getRight();
    glm::vec3 up = glm::vec3(0, 1, 0);

    if (glfwGetKey(win, GLFW_KEY_W) == GLFW_PRESS) gCam.position += front * speed * dt;
    if (glfwGetKey(win, GLFW_KEY_S) == GLFW_PRESS) gCam.position -= front * speed * dt;
    if (glfwGetKey(win, GLFW_KEY_A) == GLFW_PRESS) gCam.position -= right * speed * dt;
    if (glfwGetKey(win, GLFW_KEY_D) == GLFW_PRESS) gCam.position += right * speed * dt;
    if (glfwGetKey(win, GLFW_KEY_SPACE) == GLFW_PRESS) gCam.position += up * speed * dt;
    if (glfwGetKey(win, GLFW_KEY_LEFT_CONTROL) == GLFW_PRESS) gCam.position -= up * speed * dt;

    if (gRMB) {
        double x, y; glfwGetCursorPos(win, &x, &y);
        double dx = x - gLastX;
        double dy = y - gLastY;
        gLastX = x; gLastY = y;

        gCam.yaw += float(dx) * gCam.mouseSensitivity;
        gCam.pitch -= float(dy) * gCam.mouseSensitivity;

        if (gCam.pitch > 89.0f)  gCam.pitch = 89.0f;
        if (gCam.pitch < -89.0f) gCam.pitch = -89.0f;
    }
}

// -------------------- 主程序 --------------------
int main() {
    if (!glfwInit()) {
        fprintf(stderr, "Failed to init GLFW\n");
        return -1;
    }
    // 请求 OpenGL 4.5 Core
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 5);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow* window = glfwCreateWindow(gWinWidth, gWinHeight, "Terrain Step 2 - Window & FPS Camera", nullptr, nullptr);
    if (!window) {
        fprintf(stderr, "Failed to create GLFW window\n");
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1); // VSync 开启，减轻撕裂

    if (!gladLoadGL()) {
        fprintf(stderr, "Failed to load GL via GLAD\n");
        glfwTerminate();
        return -1;
    }

    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);
    glfwSetMouseButtonCallback(window, mouse_button_callback);

    // GL 状态
    glViewport(0, 0, gWinWidth, gWinHeight);
    glEnable(GL_DEPTH_TEST);

    // 资源
    initAxis();

    initHUD();

    initVoxelDemo();

    gLastTime = glfwGetTime();

    // 主循环
    while (!glfwWindowShouldClose(window)) {
        // 退出快捷键
        if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS) {
            glfwSetWindowShouldClose(window, GLFW_TRUE);
        }

        // 计算 dt
        double now = glfwGetTime();
        gDeltaTime = float(now - gLastTime);
        gLastTime = now;

        // 输入与相机
        glfwPollEvents();
        processCameraInput(window, gDeltaTime);

        // 渲染
        glClearColor(0.08f, 0.10f, 0.12f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        // MVP
        glm::mat4 M = glm::mat4(1.0f);
        glm::mat4 V = gCam.getView();
        float aspect = (gWinWidth > 0 && gWinHeight > 0) ? float(gWinWidth) / float(gWinHeight) : 16.f / 9.f;
        glm::mat4 P = gCam.getProj(aspect);
        glm::mat4 MVP = P * V * M;

        glUseProgram(gProg);
        glUniformMatrix4fv(gLocMVP, 1, GL_FALSE, &MVP[0][0]);

        if (gVoxelVAO != 0 && gVoxelVertexCount > 0) {
            glBindVertexArray(gVoxelVAO);
            glDrawArrays(GL_TRIANGLES, 0, gVoxelVertexCount);
            glBindVertexArray(0);
        }

        glBindVertexArray(gAxisVAO);
        glDrawArrays(GL_LINES, 0, 6); // 三条轴，一共 6 顶点
        glBindVertexArray(0);

        // --- HUD 文本 ---
        char line1[128], line2[128], line3[128];
        float fps = (gDeltaTime > 0.0f) ? (1.0f / gDeltaTime) : 0.0f;
        snprintf(line1, sizeof(line1), "FPS: %.1f   dt: %.3f ms", fps, gDeltaTime * 1000.0f);
        snprintf(line2, sizeof(line2), "Cam Pos: (%.2f, %.2f, %.2f)  Yaw: %.1f  Pitch: %.1f",
            gCam.position.x, gCam.position.y, gCam.position.z, gCam.yaw, gCam.pitch);
        snprintf(line3, sizeof(line3), "Voxel Mesh: %zu solids  %zu faces  %zu verts",
            gVoxelSolidCount, gVoxelVisibleFaces, static_cast<std::size_t>(gVoxelVertexCount));

        // 在屏幕左上角画几行
        drawText(10.0f, 10.0f, line1, (float)gWinWidth, (float)gWinHeight);
        drawText(10.0f, 28.0f, line2, (float)gWinWidth, (float)gWinHeight);
        drawText(10.0f, 46.0f, line3, (float)gWinWidth, (float)gWinHeight);

        glfwSwapBuffers(window);
    }

    // 清理
    glDeleteVertexArrays(1, &gVoxelVAO);
    glDeleteBuffers(1, &gVoxelVBO);
    gDemoChunk.reset();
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
