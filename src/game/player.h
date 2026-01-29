#pragma once
#include <glm/glm.hpp>
#include <GLFW/glfw3.h>

#include "iso_terrain_fast.h"     // IsoParams, terrainSDF/Normal
#include "game/camera.h"
#include "physics/mesh_ccd.h"

struct Player {
    glm::vec3 pos{ 0, 40, 0 };
    glm::vec3 vel{ 0, 0, 0 };
    float radius = 0.45f;
    float halfHeight = 0.9f;
    bool onGround = false;
    bool visible = false;

    // Optional: facing for rendering/debug (movement does NOT depend on yaw)
    float yaw = 0.0f;          // degrees
    float turnSpeed = 720.0f;  // deg/sec
};

struct PlayerController {
    Player player;
    glm::vec3 lastGroundN{ 0, 1, 0 };

    void placeAt(glm::vec2 xz, float offset, const IsoParams& iso);

    // NOTE: extended signature (you already introduced these flags)
    void update(GLFWwindow* win, float dt,
        const Camera& cam,
        const IsoParams& iso,
        const MeshCCD& ccd,
        bool useChaseBasis,
        bool enableSdfDepenetrate);
};
