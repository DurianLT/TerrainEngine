#pragma once

struct GLFWwindow;

struct Camera;
enum class CamMode;

struct InputState {
    bool rmb = false;
    double lastX = 0.0;
    double lastY = 0.0;
};

// 把 GLFW callbacks 绑定到“状态对象”
// - winW/winH：窗口尺寸（framebuffer 回调写入）
// - cam：更新 yaw/pitch（RMB拖拽）
// - in：记录 rmb/lastX/lastY（替代全局）
// - camMode：按 Q 切换 Chase/Free
void bindGlfwCallbacks(GLFWwindow* win,
    int* winW, int* winH,
    Camera* cam,
    InputState* in,
    CamMode* camMode);
