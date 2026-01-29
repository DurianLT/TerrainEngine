#pragma once
#include <vector>
#include <string>
#include <cstdint>
#include <fstream>

#include <glm/glm.hpp>

#include "physics/mesh_ccd.h"

// 透明边界：竖直墙的 AABB（只约束 XZ，Y 不限制）
struct BoundsXZ {
    float minX = -10.f, maxX = 10.f;
    float minZ = -10.f, maxZ = 10.f;

    bool containsSphereXZ(const glm::vec3& p, float r) const {
        return (p.x - r >= minX && p.x + r <= maxX && p.z - r >= minZ && p.z + r <= maxZ);
    }
};

struct Ball {
    glm::vec3 pos{ 0 };
    glm::vec3 vel{ 0 };
    float r = 0.2f;

    int bounceCount = 0;
    float maxY = -1e9f;
    float firstHitT = -1.0f;   // seconds since start
    bool settled = false;
    float settledT = -1.0f;
};

struct BallExperimentStats {
    // per step
    int ccdCalls = 0;
    int ccdHits = 0;
    double ccdMs = 0.0;
    double stepMs = 0.0;

    // running
    double avgCcdMs = 0.0;
    double avgStepMs = 0.0;
    double avgCalls = 0.0;
    double avgHitRate = 0.0;
    int samples = 0;
};

class BallExperiment {
public:
    void reset(uint32_t seed,
        int ballCount,
        glm::vec3 spawnPos,
        float spawnSpeedMin,
        float spawnSpeedMax,
        float spawnConeDeg,
        float ballRadius);

    void startLogging(const std::string& csvPath, const std::string& modeName,
        int fixedHz, int maxIter, int ballCount,
        const BoundsXZ& b);

    void stopLogging();

    void setRunning(bool r) { running_ = r; }
    bool isRunning() const { return running_; }

    void setDraw(bool d) { draw_ = d; }
    bool shouldDraw() const { return draw_; }

    // 进行一次 fixed dt 的物理 step
    void step(float dt, const MeshCCD& ccd, const BoundsXZ& bounds, const char* modeName);

    const std::vector<Ball>& balls() const { return balls_; }
    const BallExperimentStats& stats() const { return stats_; }
    float simTime() const { return simTime_; }

    // 可调参数
    float gravity = 20.0f;
    float restitutionGround = 0.55f;
    float restitutionWall = 0.65f;
    float friction = 0.08f;        // 碰撞后切向速度衰减（0~1，越大越“粘”）
    float airDrag = 0.01f;         // 简单线性阻尼
    float sleepSpeed = 0.35f;      // 速度低于此阈值并且持续一段时间 -> settled
    float sleepTime = 1.0f;        // 秒
    int   maxIter = 4;             // 每球每步最多碰撞次数

private:
    // helpers
    void resolveWalls(Ball& b, const BoundsXZ& bounds);
    void collideTerrain(Ball& b, float dt, const MeshCCD& ccd);

private:
    std::vector<Ball> balls_;
    BallExperimentStats stats_;
    float simTime_ = 0.0f;

    bool running_ = false;
    bool draw_ = true;

    // logging
    std::ofstream csv_;
    std::string mode_;
    BoundsXZ bounds_{};
    int fixedHz_ = 120;
};
