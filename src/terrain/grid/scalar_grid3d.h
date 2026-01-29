#pragma once
#include "grid_spec.h"
#include <vector>
#include <cstdint>
#include <string>
#include <glm/glm.hpp>

// 3D scalar grid sampled at grid points (GX*GY*GZ)
struct ScalarGrid3D {
    GridSpec spec;
    int GX = 0, GY = 0, GZ = 0;         // = nx+1, ny+1, nz+1
    std::vector<float> S;              // size GX*GY*GZ

    void resizeFromSpec(const GridSpec& s);

    inline size_t idx(int x, int y, int z) const {
        return (size_t(y) * size_t(GZ) + size_t(z)) * size_t(GX) + size_t(x);
    }

    inline float& at(int x, int y, int z) { return S[idx(x, y, z)]; }
    inline float  at(int x, int y, int z) const { return S[idx(x, y, z)]; }

    inline glm::vec3 worldPos(int x, int y, int z) const {
        return spec.origin + glm::vec3(float(x) * spec.cell, float(y) * spec.cell, float(z) * spec.cell);
    }

    bool empty() const { return S.empty(); }
};

// 用于日志/检查：grid 的统计信息
struct GridStats {
    float minV = 0.0f;
    float maxV = 0.0f;
    double meanV = 0.0;
    double rmsV = 0.0;
    size_t count = 0;

    // 采样点示例（便于日志）
    float v000 = 0.0f; // (0,0,0)
    float vCenter = 0.0f;
    float vLast = 0.0f; // (GX-1,GY-1,GZ-1)
};

GridStats computeGridStats(const ScalarGrid3D& g);
