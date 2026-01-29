#pragma once
#include <glm/glm.hpp>
#include <glm/gtc/noise.hpp>
#include <algorithm>
#include <cmath>

// ---- Noise helpers ----
inline float fbm3(const glm::vec3& p, int oct, float lac, float gain) {
    float a = 1.0f, sum = 0.0f;
    glm::vec3 q = p;
    for (int i = 0; i < oct; ++i) {
        sum += a * glm::perlin(q);
        q *= lac;
        a *= gain;
    }
    return sum;
}

inline float ridged3(const glm::vec3& p, int oct, float lac, float gain) {
    float a = 0.5f, sum = 0.0f;
    glm::vec3 q = p;
    for (int i = 0; i < oct; ++i) {
        float n = 1.0f - std::abs(glm::perlin(q));
        sum += (n * n) * a;
        q *= lac;
        a *= gain;
    }
    return sum;
}

inline float terrace(float h, float scale, float strength) {
    if (strength <= 0.0f) return h;
    float t = std::floor(h / scale + 0.5f) * scale;
    strength = std::clamp(strength, 0.0f, 1.0f);
    return h * (1.0f - strength) + t * strength;
}

// ---- SDF primitives ----
inline float cylinderSDF(const glm::vec3& p, const glm::vec3& a, const glm::vec3& b, float r) {
    glm::vec3 pa = p - a;
    glm::vec3 ba = b - a;
    float h = std::clamp(glm::dot(pa, ba) / glm::dot(ba, ba), 0.0f, 1.0f);
    return glm::length(pa - ba * h) - r;
}
