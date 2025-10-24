#pragma once
#include <vector>
#include <glm/glm.hpp>

// 与你现有的 VoxelMesh 一致的布局：每顶点 6 floats (pos.xyz + color.rgb)
struct IsoMesh {
    std::vector<float> vertexData;
    std::size_t vertexCount = 0;
    std::size_t faceCount = 0; // 三角形数
};

struct IsoParams {
    // 采样网格分辨率（cell 数量，不含角点）
    int nx = 96, ny = 64, nz = 96;
    // 单个 cell 的物理尺寸
    float cell = 0.5f;
    // 等值面水平
    float iso = 0.0f;

    // 地形/洞穴参数
    float baseHeight = 16.0f;   // 大致地表高度
    float mountainAmp = 12.0f;  // 山体起伏幅度
    float cavesAmp = 0.75f;     // 洞穴强度
    float terraces = 0.0f;      // 台阶层理强度 (0~1)

    unsigned seed = 1337;       // 噪声 seed
};

// 构建等值面网格（Surface Nets）
IsoMesh buildIsoSurface(const IsoParams& p);

// 计算法线（对 density 的梯度），用于着色
glm::vec3 estimateNormal(const IsoParams& p, const glm::vec3& pws);

// 供你在片元着色或 CPU 端用的着色小助手（基于海拔/坡度）
glm::vec3 terrainColor(const glm::vec3& posWS, const glm::vec3& nrmWS, float snowHeight = 24.0f);
