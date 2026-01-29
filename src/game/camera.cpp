#include "game/camera.h"

#include <algorithm>
#include <cmath>

#include <GLFW/glfw3.h>
#include "iso_terrain_fast.h" // terrainSDistApprox, terrainNormal

glm::vec3 Camera::getFront() const {
    float cy = cosf(glm::radians(yaw));
    float sy = sinf(glm::radians(yaw));
    float cp = cosf(glm::radians(pitch));
    float sp = sinf(glm::radians(pitch));
    return glm::normalize(glm::vec3(cy * cp, sp, sy * cp));
}

glm::mat4 Camera::getView() const {
    return glm::lookAt(position, position + getFront(), glm::vec3(0, 1, 0));
}

glm::mat4 Camera::getProj(float aspect) const {
    return glm::perspective(glm::radians(fov), aspect, 0.1f, 400.0f);
}

void simulateFreeCamera(GLFWwindow* win, Camera& cam, float dt) {
    glm::vec3 fwd = cam.getFront();
    glm::vec3 right = glm::normalize(glm::cross(fwd, glm::vec3(0, 1, 0)));
    glm::vec3 up(0, 1, 0);

    glm::vec3 wish(0.0f);
    if (glfwGetKey(win, GLFW_KEY_W) == GLFW_PRESS) wish += fwd;
    if (glfwGetKey(win, GLFW_KEY_S) == GLFW_PRESS) wish -= fwd;
    if (glfwGetKey(win, GLFW_KEY_A) == GLFW_PRESS) wish -= right;
    if (glfwGetKey(win, GLFW_KEY_D) == GLFW_PRESS) wish += right;
    if (glfwGetKey(win, GLFW_KEY_SPACE) == GLFW_PRESS) wish += up;
    if (glfwGetKey(win, GLFW_KEY_LEFT_CONTROL) == GLFW_PRESS ||
        glfwGetKey(win, GLFW_KEY_C) == GLFW_PRESS) wish -= up;

    float speed = (glfwGetKey(win, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS) ? 16.0f : 8.0f;
    if (glm::length(wish) > 1e-6f) {
        cam.position += glm::normalize(wish) * speed * dt;
    }
}

// ------------------------------------------------------------
// SDF helpers (your convention: OUTSIDE is NEGATIVE)
// s < 0  => outside
// outsideDist = -s
// penetration when outsideDist < radius
// ------------------------------------------------------------
static glm::vec3 pushOutIfInside(const IsoParams& terrain, const glm::vec3& p, float radius) {
    glm::vec3 out = p;
    for (int i = 0; i < 12; ++i) {
        float s = terrainSDistApprox(terrain, out);
        float outsideDist = -s;
        float pen = radius - outsideDist;
        if (pen <= 0.0006f) break;

        glm::vec3 n = terrainNormal(terrain, out);
        if (glm::dot(n, n) < 1e-8f) n = glm::vec3(0, 1, 0);
        out += glm::normalize(n) * (pen + 0.0015f);
    }
    return out;
}

struct CamHitResult {
    glm::vec3 pos;
    bool hit;
    float hitT; // along [0..total]
};

static CamHitResult solveCameraCollision(const IsoParams& terrain,
    const glm::vec3& eyeFrom,
    const glm::vec3& target,
    float camRadius)
{
    CamHitResult r{};
    r.pos = target;
    r.hit = false;
    r.hitT = 0.0f;

    glm::vec3 dir = target - eyeFrom;
    float total = glm::length(dir);
    if (total < 1e-6f) return r;
    dir /= total;

    // push start out (prevents immediate oscillation)
    glm::vec3 start = pushOutIfInside(terrain, eyeFrom, camRadius);

    float t = 0.0f;
    float lastSafeT = 0.0f;

    const int kMax = 96;
    for (int i = 0; i < kMax; ++i) {
        glm::vec3 p = start + dir * t;

        float s = terrainSDistApprox(terrain, p);
        float outsideDist = -s;
        float gap = outsideDist - camRadius;

        if (gap <= 0.0f) {
            // refine between lastSafeT and t
            float a = lastSafeT;
            float b = t;
            for (int it = 0; it < 18; ++it) {
                float m = 0.5f * (a + b);
                glm::vec3 pm = start + dir * m;
                float sm = terrainSDistApprox(terrain, pm);
                float om = -sm;
                float gm = om - camRadius;
                if (gm > 0.0f) a = m; else b = m;
            }

            float safeT = a;
            glm::vec3 out = start + dir * safeT;

            // small backoff (avoid surface jitter)
            out -= dir * 0.03f;
            out = pushOutIfInside(terrain, out, camRadius);

            r.pos = out;
            r.hit = true;
            r.hitT = safeT;
            return r;
        }

        lastSafeT = t;

        // conservative step
        float step = std::clamp(gap * 0.65f, 0.02f, 0.35f);
        t += step;

        if (t >= total) {
            glm::vec3 out = pushOutIfInside(terrain, target, camRadius);
            r.pos = out;
            r.hit = false;
            r.hitT = total;
            return r;
        }
    }

    // failed trace -> last safe
    glm::vec3 out = start + dir * lastSafeT;
    out = pushOutIfInside(terrain, out, camRadius);

    r.pos = out;
    r.hit = true;   // treat as hit to avoid aggressive recover
    r.hitT = lastSafeT;
    return r;
}

// ------------------------------------------------------------
// Chase camera with hysteresis distance (anti-jitter)
// ------------------------------------------------------------
void updateChaseCamera(const IsoParams& terrain, Camera& cam,
    const glm::vec3& playerPos, float dt)
{
    // Tunables
    const float kTargetDist = 8.0f;
    const float kUp = 2.6f;
    const float kEyeUp = 1.5f;
    const float kCamRadius = 0.28f;

    // Distance hysteresis: shrink immediately on hit, recover slowly otherwise
    static float sDist = kTargetDist;     // current used distance
    const float recoverSpeed = 3.5f;      // meters/sec (smaller => smoother, less jitter)
    const float minDist = 1.2f;

    float yawRad = glm::radians(cam.yaw);
    glm::vec3 back(-cosf(yawRad), 0.0f, -sinf(yawRad));

    glm::vec3 eyeFrom = playerPos + glm::vec3(0.0f, kEyeUp, 0.0f);

    // 1) propose desired point based on current distance (not always kTargetDist)
    glm::vec3 desired = playerPos + back * sDist + glm::vec3(0.0f, kUp, 0.0f);

    // 2) solve collision towards that desired
    CamHitResult col = solveCameraCollision(terrain, eyeFrom, desired, kCamRadius);

    // compute achieved distance along back direction (project)
    float achievedDist = glm::dot((col.pos - (playerPos + glm::vec3(0.0f, kUp, 0.0f))), back);
    achievedDist = std::clamp(achievedDist, minDist, kTargetDist);

    if (col.hit) {
        // hit => clamp distance immediately (only shrink)
        sDist = std::min(sDist, achievedDist);
    }
    else {
        // no hit => recover slowly to target
        sDist = std::min(kTargetDist, sDist + recoverSpeed * dt);
    }

    // 3) re-evaluate with updated sDist (optional but stabilizes)
    desired = playerPos + back * sDist + glm::vec3(0.0f, kUp, 0.0f);
    col = solveCameraCollision(terrain, eyeFrom, desired, kCamRadius);

    glm::vec3 fixed = pushOutIfInside(terrain, col.pos, kCamRadius);

    // 4) smooth position (separate from distance hysteresis)
    float t = std::clamp(1.0f - expf(-10.0f * dt), 0.0f, 1.0f);
    cam.position = glm::mix(cam.position, fixed, t);
}
