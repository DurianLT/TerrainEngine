#pragma once
#include <vector>
#include <cstdint>
#include <glm/glm.hpp>

#include "iso_terrain_fast.h" 

struct IsoParams;

// 传统地形：x,z -> y 的高度场
struct HeightmapTerrain {
    int NX = 128;
    int NZ = 128;
    float cell = 0.6f;
    glm::vec3 origin = glm::vec3(0.0f);

    // CPU mesh
    std::vector<float> vtx;   // pos(3) + nrm(3)
    std::vector<uint32_t> idx;

    // GL
    unsigned vao = 0, vbo = 0, ebo = 0;
    int indexCount = 0;

    // params copy
    IsoParams P{};

    bool buildCPU(const IsoParams& params, int nx, int nz, float cellSize, glm::vec3 originWS);
    bool uploadGL();
    void shutdown();

    // collision helpers
    float sampleHeightBilinear(float xWS, float zWS) const;
    glm::vec3 sampleNormal(float xWS, float zWS) const;

private:
    float heightFunc(float xWS, float zWS) const;
};
