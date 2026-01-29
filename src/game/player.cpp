#include "game/player.h"

#include <algorithm>
#include <cmath>

#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>

// local helpers ---------------------------------------------------
static void terrainXZBounds(const IsoParams& P, float& minX, float& maxX, float& minZ, float& maxZ) {
    float halfX = 0.5f * P.nx * P.cell;
    float halfZ = 0.5f * P.nz * P.cell;
    minX = -halfX; maxX = halfX; minZ = -halfZ; maxZ = halfZ;
}

static bool isInsideTerrainXZ(const IsoParams& P, const glm::vec2& xz) {
    float minX, maxX, minZ, maxZ;
    terrainXZBounds(P, minX, maxX, minZ, maxZ);
    const float eps = 1e-4f;
    return (xz.x >= minX - eps && xz.x <= maxX + eps && xz.y >= minZ - eps && xz.y <= maxZ + eps);
}

static bool findGroundHeightAtXZ(const IsoParams& iso, const glm::vec2& xz,
    float yTop, float yBottom, float step,
    float& outY)
{
    float prevY = yTop;
    float prevS = terrainSDF(iso, glm::vec3(xz.x, prevY, xz.y));

    for (float y = yTop - step; y >= yBottom; y -= step) {
        float s = terrainSDF(iso, glm::vec3(xz.x, y, xz.y));
        if (prevS < 0.0f && s >= 0.0f) {
            float a = y, b = prevY;
            for (int i = 0; i < 24; ++i) {
                float m = 0.5f * (a + b);
                float sm = terrainSDF(iso, glm::vec3(xz.x, m, xz.y));
                if (sm >= 0.0f) a = m; else b = m;
            }
            outY = 0.5f * (a + b);
            return true;
        }
        prevY = y; prevS = s;
    }
    return false;
}

struct Capsule { glm::vec3 center; float halfHeight; float radius; };

static float sampleCapsuleAxisMinSDF(const IsoParams& iso, const Capsule& cap, glm::vec3* outN = nullptr) {
    const int kSamples = 5;
    static const float tS[kSamples] = { -1.f, -0.5f, 0.f, 0.5f, 1.f };
    const glm::vec3 up(0, 1, 0);

    float minS = 1e9f;
    glm::vec3 minPos = cap.center;

    for (int i = 0; i < kSamples; ++i) {
        glm::vec3 p = cap.center + up * (tS[i] * cap.halfHeight);
        float s = terrainSDistApprox(iso, p);
        if (s < minS) { minS = s; minPos = p; }
    }

    if (outN) *outN = terrainNormal(iso, minPos);
    return minS;
}

static bool depenetrateCapsule(const IsoParams& iso, Capsule& cap, int maxIters = 32, float epsilon = 0.001f) {
    bool any = false;
    for (int i = 0; i < maxIters; ++i) {
        glm::vec3 n;
        float minS = sampleCapsuleAxisMinSDF(iso, cap, &n);

        float outsideDist = -minS;
        float pen = cap.radius - outsideDist;
        if (pen <= epsilon) return any;

        cap.center += n * (pen + epsilon);
        any = true;
    }
    return any;
}

// PlayerController -------------------------------------------------
void PlayerController::placeAt(glm::vec2 xz, float offset, const IsoParams& iso) {
    if (!isInsideTerrainXZ(iso, xz)) {
        player.pos = glm::vec3(0, 60, 0);
        player.vel = glm::vec3(0);
        player.visible = true;
        player.onGround = false;
        lastGroundN = glm::vec3(0, 1, 0);
        return;
    }

    const float yTop = iso.baseHeight + iso.mountainAmp * 2.0f + 60.0f;
    const float yBottom = -60.0f;

    float surfaceY = 0.0f;
    if (!findGroundHeightAtXZ(iso, xz, yTop, yBottom, 1.0f, surfaceY)) {
        player.pos = glm::vec3(xz.x, 60.0f, xz.y);
        player.vel = glm::vec3(0);
        player.visible = true;
        player.onGround = false;
        lastGroundN = glm::vec3(0, 1, 0);
        return;
    }

    player.pos = glm::vec3(xz.x, surfaceY + offset, xz.y);
    player.vel = glm::vec3(0);
    player.visible = true;
    player.onGround = false;
    lastGroundN = glm::vec3(0, 1, 0);
}

void PlayerController::update(GLFWwindow* win, float dt,
    const Camera& cam,
    const IsoParams& iso,
    const MeshCCD& ccd,
    bool useChaseBasis,
    bool enableSdfDepenetrate)
{
    if (!player.visible) return;

    // ---------------- input (local 2D) ----------------
    float inX = 0.0f, inZ = 0.0f;
    if (glfwGetKey(win, GLFW_KEY_W) == GLFW_PRESS) inZ += 1.0f;
    if (glfwGetKey(win, GLFW_KEY_S) == GLFW_PRESS) inZ -= 1.0f;
    if (glfwGetKey(win, GLFW_KEY_D) == GLFW_PRESS) inX += 1.0f;
    if (glfwGetKey(win, GLFW_KEY_A) == GLFW_PRESS) inX -= 1.0f;

    glm::vec2 in(inX, inZ);
    float inLen = glm::length(in);

    // ---------------- camera basis in XZ ----------------
    // IMPORTANT:
    // - Chase: use actual view direction (camera -> player) projected to XZ
    // - Free: use camera front projected to XZ
    glm::vec3 camFwd(0, 0, -1);

    if (useChaseBasis) {
        camFwd = player.pos - cam.position; // camera -> player
        camFwd.y = 0.0f;
        if (glm::length(camFwd) < 1e-6f) camFwd = glm::vec3(0, 0, -1);
        camFwd = glm::normalize(camFwd);
    }
    else {
        camFwd = cam.getFront();
        camFwd.y = 0.0f;
        if (glm::length(camFwd) < 1e-6f) camFwd = glm::vec3(0, 0, -1);
        camFwd = glm::normalize(camFwd);
    }

    glm::vec3 camRight = glm::normalize(glm::cross(camFwd, glm::vec3(0, 1, 0)));

    // ---------------- wish direction (world) ----------------
    glm::vec3 wish(0.0f);
    if (inLen > 1e-4f) {
        glm::vec2 nn = in / inLen; // normalized input
        wish = camRight * nn.x + camFwd * nn.y;
    }

    float maxSpeed = (glfwGetKey(win, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS) ? 8.0f : 5.0f;

    if (glm::length(wish) > 1e-6f) {
        wish = glm::normalize(wish) * maxSpeed;

        if (player.onGround) {
            float wn = glm::dot(wish, lastGroundN);
            wish -= lastGroundN * wn; // project onto ground plane
        }
    }

    // ---------------- optional: face move direction ----------------
    if (glm::length(wish) > 1e-4f) {
        float desiredYaw = glm::degrees(std::atan2(wish.x, wish.z));

        auto wrap180 = [](float a) {
            while (a > 180.0f) a -= 360.0f;
            while (a < -180.0f) a += 360.0f;
            return a;
            };

        float delta = wrap180(desiredYaw - player.yaw);
        float maxStep = player.turnSpeed * dt;
        delta = std::clamp(delta, -maxStep, maxStep);
        player.yaw += delta;
    }

    // ---------------- accel toward wish velocity ----------------
    float accel = player.onGround ? 30.0f : 10.0f;

    glm::vec3 horizVel = player.vel;
    glm::vec3 base = horizVel - glm::dot(horizVel, lastGroundN) * lastGroundN;
    glm::vec3 wishDelta = wish - base;

    float dv = glm::length(wishDelta);
    if (dv > 0.0f) {
        glm::vec3 add = (wishDelta / dv) * accel * dt;
        if (glm::length(add) > dv) add = wishDelta;
        player.vel += add;
    }

    // ---------------- gravity + friction ----------------
    const float gravity = 20.0f;
    if (player.onGround) {
        glm::vec3 gvec(0.0f, -gravity, 0.0f);
        float gn = glm::dot(gvec, lastGroundN);
        glm::vec3 gN = lastGroundN * gn;
        player.vel += gN * dt;

        glm::vec3 vN = lastGroundN * glm::dot(player.vel, lastGroundN);
        glm::vec3 vT = player.vel - vN;

        const float staticFricThresh = 1.0f;
        float vT2 = glm::dot(vT, vT);
        if (vT2 < staticFricThresh * staticFricThresh) {
            if (glm::dot(wish, wish) < 1e-6f) vT = glm::vec3(0.0f);
        }
        else {
            const float dynamicFric = 12.0f;
            vT *= std::max(0.0f, 1.0f - dynamicFric * dt);
        }

        player.vel = vN + vT;
    }
    else {
        player.vel.y -= gravity * dt;
    }

    // ---------------- jump ----------------
    if (player.onGround && glfwGetKey(win, GLFW_KEY_SPACE) == GLFW_PRESS) {
        player.vel += lastGroundN * 9.5f;
        player.onGround = false;
    }

    // ---------------- depenetrate (SDF only) ----------------
    Capsule cap{ player.pos, player.halfHeight, player.radius };
    if (enableSdfDepenetrate) {
        depenetrateCapsule(iso, cap, 8, 0.0006f);
    }

    // ---------------- CCD sweep ----------------
    glm::vec3 remain = player.vel * dt;
    const int kMaxBounces = 3;
    player.onGround = false;

    for (int b = 0; b < kMaxBounces; ++b) {
        if (glm::dot(remain, remain) < 1e-12f) break;

        SweepHitMesh h = ccd.sweepSphere(cap.center, remain, cap.radius);
        if (!h.hit || h.toi >= 1.0f) {
            cap.center += remain;
            remain = glm::vec3(0.0f);
            break;
        }

        cap.center += remain * h.toi;

        glm::vec3 n = glm::normalize(h.normal);

        if (glm::dot(n, glm::vec3(0, 1, 0)) > 0.0f && glm::dot(player.vel, n) <= 0.0f) {
            player.onGround = true;
            lastGroundN = n;

            float vn = glm::dot(player.vel, n);
            if (vn < 0.0f) player.vel -= n * vn;
        }

        float vnRemain = glm::dot(remain, n);
        glm::vec3 slide = remain - n * vnRemain;

        remain = slide * (1.0f - h.toi);
        cap.center += n * std::max(0.0005f, 0.004f * player.radius);
    }

    player.pos = cap.center;

    if (player.pos.y < -500.0f) {
        placeAt(glm::vec2(0.0f, 0.0f), 3.0f, iso);
        player.vel = glm::vec3(0);
        player.onGround = false;
        lastGroundN = glm::vec3(0, 1, 0);
    }
}
