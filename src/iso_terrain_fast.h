#pragma once
#include <vector>
#include <glm/glm.hpp>

struct IsoMesh {
    std::vector<float> vertexData; // [Px,Py,Pz,R,G,B] * N
    std::size_t vertexCount = 0;
    std::size_t faceCount = 0;   // 三角形数
};

struct IsoParams {
    int   nx = 80, ny = 48, nz = 80; // 安全的默认分辨率
    float cell = 0.6f;
    float iso = 0.0f;

    float baseHeight = 16.0f;
    float mountainAmp = 12.0f;
    float cavesAmp = 0.75f;
    float terraces = 0.35f;

    unsigned seed = 1337;
};

// 生成等值面（预计算标量场和梯度，单线程版）
IsoMesh buildIsoSurfaceFast(const IsoParams& p);

// 与之前相同的着色器侧配套
glm::vec3 terrainColor(const glm::vec3& posWS, const glm::vec3& nrmWS, float snowHeight = 24.0f);
