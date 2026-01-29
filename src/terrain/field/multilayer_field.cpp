#include "multilayer_field.h"
#include "field_common.h"
#include <sstream>

float MultiLayerField::eval(const glm::vec3& p) const {
    // ---- base terrain height ----
    glm::vec3 q2d(p.x * mP.base2DScale, 0.0f, p.z * mP.base2DScale);

    float hRidged = mP.mountainAmp * ridged3(q2d, 5, 2.0f, 0.5f);
    float hFbm = 3.0f * fbm3(p * mP.fbm3DScale, 4, 2.0f, 0.5f);

    float terrainH = mP.baseHeight + hRidged + hFbm;
    terrainH = terrace(terrainH, 2.2f, mP.terraces);

    // ---- caves: carve empty space ----
    float cave = 0.0f;
    if (mP.enableCaves && mP.cavesAmp > 1e-6f) {
        float c = glm::simplex(p * mP.cavesScale + mP.cavesOffset);
        c = std::abs(c);
        c = glm::smoothstep(mP.cavesSmoothLo, mP.cavesSmoothHi, c); // 0..1
        cave = mP.cavesAmp * c;
    }

    // density: (terrainH - y) is solid below ground; caves subtract solid -> create holes
    float d = (terrainH - p.y) - (cave)*mP.hollowMultiplier;

    // iso bias shifts boundary
    return d - mP.isoBias;
}

std::string MultiLayerField::describe() const {
    std::ostringstream oss;
    oss << "MultiLayerField{"
        << "baseHeight=" << mP.baseHeight
        << ", mountainAmp=" << mP.mountainAmp
        << ", terraces=" << mP.terraces
        << ", caves=" << (mP.enableCaves ? "on" : "off")
        << ", cavesAmp=" << mP.cavesAmp
        << ", isoBias=" << mP.isoBias
        << "}";
    return oss.str();
}
