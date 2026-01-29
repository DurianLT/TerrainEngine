#include "tunnel_field.h"
#include "field_common.h"
#include <sstream>

float TunnelField::eval(const glm::vec3& p) const {
    // Base: a big solid slab under groundY.
    // We create density positive below groundY, negative above groundY.
    // d_base = (groundY - p.y) makes below ground solid.
    float dBase = (mP.groundY - p.y);

    // Optional thickness clamp (not strictly needed, but keeps range sane)
    dBase = std::clamp(dBase, -mP.groundThickness, mP.groundThickness);

    // Carve tunnel(s): inside cylinder => SDF < 0, we want to subtract solid when inside.
    float carve = 0.0f;

    if (mP.enableTunnelX) {
        glm::vec3 a(-mP.tunnelHalfLen, mP.tunnelY, 0.0f);
        glm::vec3 b(mP.tunnelHalfLen, mP.tunnelY, 0.0f);
        float sx = cylinderSDF(p, a, b, mP.tunnelRadius); // <0 inside
        carve = std::max(carve, std::max(0.0f, -sx));     // positive inside
    }
    if (mP.enableTunnelZ) {
        glm::vec3 a(0.0f, mP.tunnelY, -mP.tunnelHalfLen);
        glm::vec3 b(0.0f, mP.tunnelY, mP.tunnelHalfLen);
        float sz = cylinderSDF(p, a, b, mP.tunnelRadius);
        carve = std::max(carve, std::max(0.0f, -sz));
    }

    // Optional perturb: make walls slightly noisy to stress-test collision
    float pert = 0.0f;
    if (mP.enablePerturb && mP.perturbAmp > 0.0f) {
        pert = mP.perturbAmp * glm::perlin(p * mP.perturbScale);
    }

    float d = dBase - (carve * mP.carveMultiplier) + pert;

    return d - mP.isoBias;
}

std::string TunnelField::describe() const {
    std::ostringstream oss;
    oss << "TunnelField{"
        << "groundY=" << mP.groundY
        << ", tunnel=(" << (mP.enableTunnelX ? "X" : "")
        << (mP.enableTunnelZ ? "Z" : "") << ")"
        << ", y=" << mP.tunnelY
        << ", r=" << mP.tunnelRadius
        << ", halfLen=" << mP.tunnelHalfLen
        << ", isoBias=" << mP.isoBias
        << "}";
    return oss.str();
}
