#include <glad/glad.h> 
#include <GLFW/glfw3.h>

#include "heightmap_terrain.h"
#include "iso_terrain_fast.h"      // for IsoParams
#include <glm/gtc/noise.hpp>
#include <algorithm>
#include <cmath>

static float fbm2(float x, float z, int oct, float lac, float gain) {
    float a = 1.0f, sum = 0.0f;
    glm::vec2 p(x, z);
    for (int i = 0; i < oct; ++i) {
        sum += a * glm::perlin(glm::vec2(p.x, p.y));
        p *= lac;
        a *= gain;
    }
    return sum;
}
static float ridged2(float x, float z, int oct, float lac, float gain) {
    float a = 0.5f, sum = 0.0f;
    glm::vec2 p(x, z);
    for (int i = 0; i < oct; ++i) {
        float n = 1.0f - std::abs(glm::perlin(glm::vec2(p.x, p.y)));
        sum += (n * n) * a;
        p *= lac;
        a *= gain;
    }
    return sum;
}
static float terraceHeight(float h, float scale, float strength) {
    if (strength <= 0.0f) return h;
    float t = std::floor(h / scale + 0.5f) * scale;
    float k = std::clamp(strength, 0.0f, 1.0f);
    return h * (1.0f - k) + t * k;
}

float HeightmapTerrain::heightFunc(float xWS, float zWS) const {
    // 复用你原来的风格：ridged + fbm + terrace
    float s = 0.05f;
    float hRidged = P.mountainAmp * ridged2(xWS * s, zWS * s, 5, 2.0f, 0.5f);
    float hFbm = 3.0f * fbm2(xWS * 0.03f, zWS * 0.03f, 4, 2.0f, 0.5f);
    float h = P.baseHeight + hRidged + hFbm;
    h = terraceHeight(h, 2.2f, P.terraces);
    return h;
}

bool HeightmapTerrain::buildCPU(const IsoParams& params, int nx, int nz, float cellSize, glm::vec3 originWS) {
    P = params;
    NX = nx; NZ = nz; cell = cellSize; origin = originWS;

    const int VX = NX + 1;
    const int VZ = NZ + 1;

    vtx.clear();
    idx.clear();
    vtx.resize(size_t(VX) * VZ * 6);

    auto vIndex = [&](int x, int z)->size_t { return size_t(z) * VX + x; };

    // 1) positions
    for (int z = 0; z < VZ; ++z) {
        for (int x = 0; x < VX; ++x) {
            float wx = origin.x + x * cell;
            float wz = origin.z + z * cell;
            float wy = heightFunc(wx, wz);

            size_t vi = vIndex(x, z) * 6;
            vtx[vi + 0] = wx;
            vtx[vi + 1] = wy;
            vtx[vi + 2] = wz;
            // nrm placeholder
            vtx[vi + 3] = 0.0f;
            vtx[vi + 4] = 1.0f;
            vtx[vi + 5] = 0.0f;
        }
    }

    // 2) normals via central diff on height
    auto heightAtGrid = [&](int gx, int gz)->float {
        gx = std::max(0, std::min(VX - 1, gx));
        gz = std::max(0, std::min(VZ - 1, gz));
        size_t vi = vIndex(gx, gz) * 6;
        return vtx[vi + 1];
        };

    for (int z = 0; z < VZ; ++z) {
        for (int x = 0; x < VX; ++x) {
            float hL = heightAtGrid(x - 1, z);
            float hR = heightAtGrid(x + 1, z);
            float hD = heightAtGrid(x, z - 1);
            float hU = heightAtGrid(x, z + 1);

            // y = h(x,z) => normal ~ (-dh/dx, 1, -dh/dz)
            float dhdx = (hR - hL) / (2.0f * cell);
            float dhdz = (hU - hD) / (2.0f * cell);
            glm::vec3 n(-dhdx, 1.0f, -dhdz);
            n = glm::normalize(n);

            size_t vi = vIndex(x, z) * 6;
            vtx[vi + 3] = n.x;
            vtx[vi + 4] = n.y;
            vtx[vi + 5] = n.z;
        }
    }

    // 3) indices (two triangles per cell)
    idx.reserve(size_t(NX) * NZ * 6);
    for (int z = 0; z < NZ; ++z) {
        for (int x = 0; x < NX; ++x) {
            uint32_t i0 = uint32_t(vIndex(x, z));
            uint32_t i1 = uint32_t(vIndex(x + 1, z));
            uint32_t i2 = uint32_t(vIndex(x + 1, z + 1));
            uint32_t i3 = uint32_t(vIndex(x, z + 1));
            // CCW
            idx.push_back(i0); idx.push_back(i1); idx.push_back(i2);
            idx.push_back(i0); idx.push_back(i2); idx.push_back(i3);
        }
    }

    indexCount = (int)idx.size();
    return true;
}

bool HeightmapTerrain::uploadGL() {
    if (vao == 0) {
        glGenVertexArrays(1, &vao);
        glGenBuffers(1, &vbo);
        glGenBuffers(1, &ebo);
    }
    glBindVertexArray(vao);

    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, vtx.size() * sizeof(float), vtx.data(), GL_STATIC_DRAW);

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, idx.size() * sizeof(uint32_t), idx.data(), GL_STATIC_DRAW);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(float) * 6, (void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(float) * 6, (void*)(sizeof(float) * 3));

    glBindVertexArray(0);
    return true;
}

void HeightmapTerrain::shutdown() {
    if (ebo) glDeleteBuffers(1, &ebo);
    if (vbo) glDeleteBuffers(1, &vbo);
    if (vao) glDeleteVertexArrays(1, &vao);
    vao = vbo = ebo = 0;
    vtx.clear(); idx.clear();
}

float HeightmapTerrain::sampleHeightBilinear(float xWS, float zWS) const {
    // convert to grid space
    float fx = (xWS - origin.x) / cell;
    float fz = (zWS - origin.z) / cell;

    int x0 = (int)std::floor(fx);
    int z0 = (int)std::floor(fz);
    float tx = fx - x0;
    float tz = fz - z0;

    const int VX = NX + 1;
    const int VZ = NZ + 1;
    auto clampi = [&](int v, int lo, int hi) { return std::max(lo, std::min(hi, v)); };
    x0 = clampi(x0, 0, VX - 2);
    z0 = clampi(z0, 0, VZ - 2);
    int x1 = x0 + 1;
    int z1 = z0 + 1;

    auto vIndex = [&](int x, int z)->size_t { return size_t(z) * VX + x; };
    auto hAt = [&](int x, int z)->float {
        size_t vi = vIndex(x, z) * 6;
        return vtx[vi + 1];
        };

    float h00 = hAt(x0, z0);
    float h10 = hAt(x1, z0);
    float h01 = hAt(x0, z1);
    float h11 = hAt(x1, z1);

    float hx0 = h00 * (1.0f - tx) + h10 * tx;
    float hx1 = h01 * (1.0f - tx) + h11 * tx;
    return hx0 * (1.0f - tz) + hx1 * tz;
}

glm::vec3 HeightmapTerrain::sampleNormal(float xWS, float zWS) const {
    const float e = std::max(0.5f * cell, 0.05f);
    float hL = sampleHeightBilinear(xWS - e, zWS);
    float hR = sampleHeightBilinear(xWS + e, zWS);
    float hD = sampleHeightBilinear(xWS, zWS - e);
    float hU = sampleHeightBilinear(xWS, zWS + e);

    float dhdx = (hR - hL) / (2.0f * e);
    float dhdz = (hU - hD) / (2.0f * e);
    glm::vec3 n(-dhdx, 1.0f, -dhdz);
    return glm::normalize(n);
}
