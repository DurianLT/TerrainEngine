#pragma once
#include "density_field.h"
#include <glm/glm.hpp>
#include <string>

// TunnelField：提供一个可控的水平隧道场（用于横向隧道实验）。
// 默认：地面以下是实体（类似一大块 solid），然后用圆柱 SDF 挖出 tunnel。
class TunnelField final : public IDensityField {
public:
    struct Params {
        // ---- base solid block ----
        float groundY = 0.0f;       // y < groundY 是实体（越往下越实）
        float groundThickness = 200.0f; // 实体块厚度（足够大即可）
        float isoBias = 0.0f;

        // ---- tunnel geometry ----
        bool  enableTunnelX = true; // X 方向隧道
        bool  enableTunnelZ = false;// Z 方向隧道（可做十字）
        float tunnelY = 6.0f;
        float tunnelRadius = 1.6f;
        float tunnelHalfLen = 40.0f; // 隧道半长

        // ---- carve strength ----
        float carveMultiplier = 8.0f; // 类似你原来的 *(tunnel)*8

        // ---- optional: add small noise perturb (for robustness testing) ----
        bool  enablePerturb = false;
        float perturbAmp = 0.0f;
        float perturbScale = 0.05f;
    };

    explicit TunnelField(Params p) : mP(p) {}

    float eval(const glm::vec3& pWS) const override;
    const char* name() const override { return "TunnelField"; }
    std::string describe() const override;

    const Params& params() const { return mP; }

private:
    Params mP;
};
