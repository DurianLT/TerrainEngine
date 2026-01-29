#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

struct GLFWwindow;
struct IsoParams;

enum class CamMode { Chase, Free };

struct Camera {
    glm::vec3 position{ 0.0f, 20.0f, 30.0f };
    float yaw = -135.0f;
    float pitch = -15.0f;
    float fov = 60.0f;
    float mouseSens = 0.12f;

    glm::vec3 getFront() const;
    glm::mat4 getView() const;
    glm::mat4 getProj(float aspect) const;
};

// 自由相机：WASD/Space/Ctrl/C + Shift加速（RMB 视角由 input_glfw 控制）
void simulateFreeCamera(GLFWwindow* win, Camera& cam, float dt);

// 追随相机：包含防穿地的“相机球体碰撞”修正
void updateChaseCamera(const IsoParams& terrain, Camera& cam,
    const glm::vec3& playerPos, float dt);
