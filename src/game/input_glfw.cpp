#include "game/input_glfw.h"
#include "game/camera.h"

#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include <glm/glm.hpp>
#include <algorithm>

struct GlfwBindings {
    int* winW = nullptr;
    int* winH = nullptr;
    Camera* cam = nullptr;
    InputState* in = nullptr;
    CamMode* camMode = nullptr;
};

static GlfwBindings* getBindings(GLFWwindow* win) {
    return reinterpret_cast<GlfwBindings*>(glfwGetWindowUserPointer(win));
}

static void framebuffer_size_callback(GLFWwindow* win, int w, int h) {
    auto* b = getBindings(win);
    if (b && b->winW) *b->winW = w;
    if (b && b->winH) *b->winH = h;
    glViewport(0, 0, w, h);
}

static void mouse_button_callback(GLFWwindow* win, int button, int action, int /*mods*/) {
    auto* b = getBindings(win);
    if (!b || !b->in) return;

    if (button == GLFW_MOUSE_BUTTON_RIGHT) {
        if (action == GLFW_PRESS) {
            b->in->rmb = true;
            glfwGetCursorPos(win, &b->in->lastX, &b->in->lastY);
            glfwSetInputMode(win, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
        }
        else if (action == GLFW_RELEASE) {
            b->in->rmb = false;
            glfwSetInputMode(win, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
        }
    }
}

static void cursor_pos_callback(GLFWwindow* win, double x, double y) {
    auto* b = getBindings(win);
    if (!b || !b->in || !b->cam) return;

    if (!b->in->rmb) {
        b->in->lastX = x;
        b->in->lastY = y;
        return;
    }

    double dx = x - b->in->lastX;
    double dy = y - b->in->lastY;
    b->in->lastX = x;
    b->in->lastY = y;

    b->cam->yaw += float(dx) * b->cam->mouseSens;
    b->cam->pitch -= float(dy) * b->cam->mouseSens;
    b->cam->pitch = glm::clamp(b->cam->pitch, -89.0f, 89.0f);
}

static void key_callback(GLFWwindow* win, int key, int /*scancode*/, int action, int /*mods*/) {
    auto* b = getBindings(win);
    if (!b || !b->camMode) return;

    if (key == GLFW_KEY_Q && action == GLFW_PRESS) {
        *b->camMode = (*b->camMode == CamMode::Chase) ? CamMode::Free : CamMode::Chase;
    }
}

void bindGlfwCallbacks(GLFWwindow* win,
    int* winW, int* winH,
    Camera* cam,
    InputState* in,
    CamMode* camMode)
{
    auto* b = new GlfwBindings();
    b->winW = winW;
    b->winH = winH;
    b->cam = cam;
    b->in = in;
    b->camMode = camMode;

    glfwSetWindowUserPointer(win, b);

    glfwSetFramebufferSizeCallback(win, framebuffer_size_callback);
    glfwSetMouseButtonCallback(win, mouse_button_callback);
    glfwSetCursorPosCallback(win, cursor_pos_callback);
    glfwSetKeyCallback(win, key_callback);
}
