#pragma once
#include <glm/glm.hpp>
#include <atomic>
#include <vector>
#include <algorithm>
#include <cmath>

// ----------------- 参数与网格 -----------------
struct IsoParams {
    int   nx = 64, ny = 32, nz = 64;
    float cell = 1.0f;
    float baseHeight = 12.0f;
    float mountainAmp = 8.0f;
    float cavesAmp = 0.5f;
    float terraces = 0.0f;
    float iso = 0.0f; // isosurface
};

struct IsoMesh {
    // 顶点格式：xyz + normal，stride=6 floats
    std::vector<float> vertexData;
    size_t vertexCount = 0;
    size_t faceCount = 0;
};

// ----------------- 对外 SDF/法线/灰模色 -----------------
float     terrainSDF(const IsoParams& p, const glm::vec3& posWS);        // >0 实体, <0 空气（密度场）
glm::vec3 terrainNormal(const IsoParams& p, const glm::vec3& posWS);     // 指向空气（外部）
glm::vec3 terrainColor(const glm::vec3& posWS, const glm::vec3& nrmWS, float height);

// ----------------- “距离化”近似：把密度 f 除以 |∇f| -----------------
// 返回的正负与 terrainSDF 相同（>0 实体 / <0 空气），但数值更接近真实距离（米）
static inline float terrainSDistApprox(const IsoParams& p, const glm::vec3& posWS) {
    const float e = std::max(0.25f, p.cell * 0.5f);
    const float f0 = terrainSDF(p, posWS);

    float fx = terrainSDF(p, posWS + glm::vec3(e, 0, 0)) - terrainSDF(p, posWS + glm::vec3(-e, 0, 0));
    float fy = terrainSDF(p, posWS + glm::vec3(0, e, 0)) - terrainSDF(p, posWS + glm::vec3(0, -e, 0));
    float fz = terrainSDF(p, posWS + glm::vec3(0, 0, e)) - terrainSDF(p, posWS + glm::vec3(0, 0, -e));

    float gradLen = glm::length(glm::vec3(fx, fy, fz)) / (2.0f * e);
    gradLen = std::max(1e-6f, gradLen);
    return f0 / gradLen;
}

// ----------------- 网格生成（Surface Nets） -----------------
IsoMesh buildIsoSurfaceFast(const IsoParams& P);
IsoMesh buildIsoSurfaceFastProgress(const IsoParams& P, std::atomic<int>* progress);
