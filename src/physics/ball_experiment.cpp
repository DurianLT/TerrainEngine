#include "physics/ball_experiment.h"

#include <random>
#include <chrono>
#include <iomanip>
#include <cmath>
#include <algorithm>

static inline double nowMs() {
    using clk = std::chrono::high_resolution_clock;
    return std::chrono::duration<double, std::milli>(clk::now().time_since_epoch()).count();
}

static glm::vec3 randomDirInCone(std::mt19937& rng, float coneDeg) {
    // cone axis = +Y
    std::uniform_real_distribution<float> U01(0.0f, 1.0f);
    float coneRad = glm::radians(coneDeg);
    float cosMax = std::cos(coneRad);

    // sample cos(theta) in [cosMax, 1]
    float u = U01(rng);
    float cosT = (1.0f - u) * 1.0f + u * cosMax;
    float sinT = std::sqrt(std::max(0.0f, 1.0f - cosT * cosT));

    float phi = 2.0f * 3.1415926f * U01(rng);
    float x = std::cos(phi) * sinT;
    float z = std::sin(phi) * sinT;
    float y = cosT;

    return glm::normalize(glm::vec3(x, y, z));
}

void BallExperiment::reset(uint32_t seed,
    int ballCount,
    glm::vec3 spawnPos,
    float spawnSpeedMin,
    float spawnSpeedMax,
    float spawnConeDeg,
    float ballRadius)
{
    std::mt19937 rng(seed);
    std::uniform_real_distribution<float> US(spawnSpeedMin, spawnSpeedMax);

    balls_.clear();
    balls_.resize(std::max(0, ballCount));

    for (int i = 0; i < ballCount; ++i) {
        Ball b;
        b.r = ballRadius;
        b.pos = spawnPos;

        glm::vec3 dir = randomDirInCone(rng, spawnConeDeg);
        float spd = US(rng);
        b.vel = dir * spd;

        // 给一点水平扰动，使分布更像“抛出”
        // 也可删掉，保持更规则
        b.vel.x *= 1.2f;
        b.vel.z *= 1.2f;

        b.bounceCount = 0;
        b.maxY = b.pos.y;
        b.firstHitT = -1.0f;
        b.settled = false;
        b.settledT = -1.0f;

        balls_[i] = b;
    }

    // reset running stats
    stats_ = BallExperimentStats{};
    simTime_ = 0.0f;
}

void BallExperiment::startLogging(const std::string& csvPath, const std::string& modeName,
    int fixedHz, int maxIter, int ballCount,
    const BoundsXZ& b)
{
    stopLogging();
    csv_.open(csvPath, std::ios::out | std::ios::trunc);
    mode_ = modeName;
    bounds_ = b;
    fixedHz_ = fixedHz;

    if (!csv_) return;

    // header: experiment condition lines + table header
    csv_ << "mode," << modeName << "\n";
    csv_ << "fixed_hz," << fixedHz << "\n";
    csv_ << "max_iter," << maxIter << "\n";
    csv_ << "ball_count," << ballCount << "\n";
    csv_ << "bounds_minX," << b.minX << "\n";
    csv_ << "bounds_maxX," << b.maxX << "\n";
    csv_ << "bounds_minZ," << b.minZ << "\n";
    csv_ << "bounds_maxZ," << b.maxZ << "\n";
    csv_ << "gravity," << gravity << "\n";
    csv_ << "e_ground," << restitutionGround << "\n";
    csv_ << "e_wall," << restitutionWall << "\n";
    csv_ << "friction," << friction << "\n";
    csv_ << "air_drag," << airDrag << "\n";
    csv_ << "sleep_speed," << sleepSpeed << "\n";
    csv_ << "sleep_time," << sleepTime << "\n";
    csv_ << "\n";

    csv_ << "t,step_ms,ccd_ms,ccd_calls,ccd_hits,hit_rate,avg_step_ms,avg_ccd_ms,avg_calls,avg_hit_rate\n";
}

void BallExperiment::stopLogging() {
    if (csv_.is_open()) csv_.close();
}

void BallExperiment::resolveWalls(Ball& b, const BoundsXZ& bounds) {
    // X walls
    if (b.pos.x - b.r < bounds.minX) {
        b.pos.x = bounds.minX + b.r;
        if (b.vel.x < 0.0f) b.vel.x = -b.vel.x * restitutionWall;
        b.bounceCount++;
        if (b.firstHitT < 0.0f) b.firstHitT = simTime_;
    }
    if (b.pos.x + b.r > bounds.maxX) {
        b.pos.x = bounds.maxX - b.r;
        if (b.vel.x > 0.0f) b.vel.x = -b.vel.x * restitutionWall;
        b.bounceCount++;
        if (b.firstHitT < 0.0f) b.firstHitT = simTime_;
    }

    // Z walls
    if (b.pos.z - b.r < bounds.minZ) {
        b.pos.z = bounds.minZ + b.r;
        if (b.vel.z < 0.0f) b.vel.z = -b.vel.z * restitutionWall;
        b.bounceCount++;
        if (b.firstHitT < 0.0f) b.firstHitT = simTime_;
    }
    if (b.pos.z + b.r > bounds.maxZ) {
        b.pos.z = bounds.maxZ - b.r;
        if (b.vel.z > 0.0f) b.vel.z = -b.vel.z * restitutionWall;
        b.bounceCount++;
        if (b.firstHitT < 0.0f) b.firstHitT = simTime_;
    }
}

void BallExperiment::collideTerrain(Ball& b, float dt, const MeshCCD& ccd) {
    glm::vec3 remain = b.vel * dt;
    const float skin = std::max(0.0005f, 0.02f * b.r);

    for (int it = 0; it < maxIter; ++it) {
        if (glm::dot(remain, remain) < 1e-12f) break;

        stats_.ccdCalls++;
        double t0 = nowMs();
        SweepHitMesh h = ccd.sweepSphere(b.pos, remain, b.r);
        double t1 = nowMs();
        stats_.ccdMs += (t1 - t0);

        if (!h.hit || h.toi >= 1.0f) {
            b.pos += remain;
            break;
        }

        stats_.ccdHits++;

        // move to impact
        b.pos += remain * h.toi;

        glm::vec3 n = glm::normalize(h.normal);
        float vn = glm::dot(b.vel, n);

        // 只在“朝向表面运动”时反弹
        if (vn < 0.0f) {
            // 反弹（恢复系数）
            b.vel = b.vel - (1.0f + restitutionGround) * vn * n;

            // 简单摩擦：切向速度衰减
            glm::vec3 vN = n * glm::dot(b.vel, n);
            glm::vec3 vT = b.vel - vN;
            vT *= std::max(0.0f, 1.0f - friction);
            b.vel = vN + vT;

            b.bounceCount++;
            if (b.firstHitT < 0.0f) b.firstHitT = simTime_;
        }

        // push out a bit to avoid re-hit
        b.pos += n * skin;

        // remaining time
        float tLeft = (1.0f - h.toi) * dt;
        remain = b.vel * tLeft;
    }
}

void BallExperiment::step(float dt, const MeshCCD& ccd, const BoundsXZ& bounds, const char* modeName) {
    if (!running_) return;

    stats_.ccdCalls = 0;
    stats_.ccdHits = 0;
    stats_.ccdMs = 0.0;
    stats_.stepMs = 0.0;

    double stepT0 = nowMs();

    simTime_ += dt;
    bounds_ = bounds;
    mode_ = modeName ? modeName : "";

    for (auto& b : balls_) {
        if (b.settled) continue;

        // gravity + drag
        b.vel.y -= gravity * dt;
        b.vel *= std::max(0.0f, 1.0f - airDrag);

        // terrain collisions via CCD
        collideTerrain(b, dt, ccd);

        // walls (transparent boundary)
        resolveWalls(b, bounds);

        // stats
        b.maxY = std::max(b.maxY, b.pos.y);

        // settle detection
        float spd2 = glm::dot(b.vel, b.vel);
        if (spd2 < sleepSpeed * sleepSpeed) {
            if (b.settledT < 0.0f) b.settledT = simTime_;
            if ((simTime_ - b.settledT) >= sleepTime) b.settled = true;
        }
        else {
            b.settledT = -1.0f;
        }
    }

    double stepT1 = nowMs();
    stats_.stepMs = (stepT1 - stepT0);

    // running averages
    stats_.samples++;
    double k = 1.0 / double(stats_.samples);
    stats_.avgStepMs = (1.0 - k) * stats_.avgStepMs + k * stats_.stepMs;
    stats_.avgCcdMs = (1.0 - k) * stats_.avgCcdMs + k * stats_.ccdMs;
    stats_.avgCalls = (1.0 - k) * stats_.avgCalls + k * double(stats_.ccdCalls);
    double hitRate = (stats_.ccdCalls > 0) ? (double(stats_.ccdHits) / double(stats_.ccdCalls)) : 0.0;
    stats_.avgHitRate = (1.0 - k) * stats_.avgHitRate + k * hitRate;

    // CSV line
    if (csv_.is_open()) {
        csv_ << std::fixed << std::setprecision(4)
            << simTime_ << ","
            << stats_.stepMs << ","
            << stats_.ccdMs << ","
            << stats_.ccdCalls << ","
            << stats_.ccdHits << ","
            << hitRate << ","
            << stats_.avgStepMs << ","
            << stats_.avgCcdMs << ","
            << stats_.avgCalls << ","
            << stats_.avgHitRate
            << "\n";
    }
}
