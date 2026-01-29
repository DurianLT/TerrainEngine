#pragma once
#include "density_field.h"
#include <glm/glm.hpp>
#include <string>

// 多层地形：地表（height-like） + 洞穴（3D噪声挖空）
// 注意：它仍然是 3D 标量场；“多层”来自洞穴/空间结构，不是多层 heightmap。
class MultiLayerField final : public IDensityField {
public:
    struct Params {
        // ---- world scaling ----
        float isoBias = 0.0f;      // 等值面偏置（相当于你原来的 P.iso）

        // ---- base terrain ----
        float baseHeight = 16.0f;
        float mountainAmp = 12.0f;
        float terraces = 0.35f;

        // ---- noise frequencies ----
        float base2DScale = 0.05f; // xz ridged noise scale
        float fbm3DScale = 0.03f; // 3D fbm perturb

        // ---- caves ----
        bool  enableCaves = true;
        float cavesAmp = 0.70f;    // 洞穴强度（越大越空）
        float cavesScale = 0.08f;  // 洞穴噪声频率
        glm::vec3 cavesOffset = glm::vec3(0.0f, 12.3f, 31.7f);
        float cavesSmoothLo = 0.35f;
        float cavesSmoothHi = 0.75f;

        // ---- output shaping ----
        float hollowMultiplier = 8.0f; // 洞穴影响倍数（你原来 *(cave)*8）
    };

    explicit MultiLayerField(Params p) : mP(p) {}

    float eval(const glm::vec3& pWS) const override;
    const char* name() const override { return "MultiLayerField"; }
    std::string describe() const override;

    const Params& params() const { return mP; }

private:
    Params mP;
};
