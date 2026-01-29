#include "surface_nets_mesher.h"
#include <glm/glm.hpp>
#include <algorithm>
#include <cmath>

static inline int clampi(int v, int lo, int hi) { return std::max(lo, std::min(hi, v)); }

// corners and edges (same as your iso_terrain_fast.cpp)
static const glm::ivec3 kCornerOff[8] = {
    {0,0,0},{1,0,0},{1,1,0},{0,1,0},
    {0,0,1},{1,0,1},{1,1,1},{0,1,1}
};
static const int kEdgeCorners[12][2] = {
    {0,1},{1,2},{2,3},{3,0},
    {4,5},{5,6},{6,7},{7,4},
    {0,4},{1,5},{2,6},{3,7}
};

// 法线来自离散标量场梯度（与你当前 normalFromGrid 一致）
static glm::vec3 normalFromGrid(const ScalarGrid3D& g, int gx, int gy, int gz) {
    // clamp to border
    int xm = clampi(gx - 1, 0, g.GX - 1), xp = clampi(gx + 1, 0, g.GX - 1);
    int ym = clampi(gy - 1, 0, g.GY - 1), yp = clampi(gy + 1, 0, g.GY - 1);
    int zm = clampi(gz - 1, 0, g.GZ - 1), zp = clampi(gz + 1, 0, g.GZ - 1);

    float dx = g.at(xp, gy, gz) - g.at(xm, gy, gz);
    float dy = g.at(gx, yp, gz) - g.at(gx, ym, gz);
    float dz = g.at(gx, gy, zp) - g.at(gx, gy, zm);

    glm::vec3 n(dx, dy, dz);
    float len = glm::length(n);
    if (len <= 1e-6f) return glm::vec3(0, 1, 0);
    return -(n / len); // 指向空气（与原实现一致）
}

bool SurfaceNetsMesher::build(
    const ScalarGrid3D& grid,
    IsoMesh& outMesh,
    const SurfaceNetsOptions& opt,
    MeshingLogger* logger,
    std::string* err
) {
    MeshingLogger local;
    if (!logger) logger = &local;
    logger->enabled = opt.logEnabled;

    auto report = [&](int v) {
        if (opt.progress) opt.progress->store(std::clamp(v, 0, 100), std::memory_order_relaxed);
        };

    // ---- validate ----
    if (grid.empty() || grid.GX <= 1 || grid.GY <= 1 || grid.GZ <= 1) {
        if (err) *err = "SurfaceNetsMesher: empty or invalid grid";
        return false;
    }
    const int NX = grid.spec.nx;
    const int NY = grid.spec.ny;
    const int NZ = grid.spec.nz;
    if (grid.GX != NX + 1 || grid.GY != NY + 1 || grid.GZ != NZ + 1) {
        if (err) *err = "SurfaceNetsMesher: grid dims mismatch with spec";
        return false;
    }

    if (opt.logInput) {
        logger->info("[Mesher] %s", formatMeshingInputSummary(grid, opt.iso).c_str());
    }

    report(0);

    // ---- Stage 1: per-cell representative vertices ----
    struct CellV {
        glm::vec3 vtx;
        bool has = false;
        int gx = 0, gy = 0, gz = 0; // nearest grid index for normal lookup
    };

    auto ci = [=](int x, int y, int z)->size_t { return (size_t(y) * size_t(NZ) + size_t(z)) * size_t(NX) + size_t(x); };
    std::vector<CellV> CV(size_t(NX) * size_t(NY) * size_t(NZ));

    const float C = grid.spec.cell;
    const glm::vec3 origin = grid.spec.origin;

    // 0..60 progress on this stage
    for (int y = 0; y < NY; ++y) {
        for (int z = 0; z < NZ; ++z) {
            for (int x = 0; x < NX; ++x) {
                // gather 8 corner samples (shift by iso)
                float s8[8];
                for (int i = 0; i < 8; ++i) {
                    glm::ivec3 o = kCornerOff[i];
                    s8[i] = grid.at(x + o.x, y + o.y, z + o.z) - opt.iso;
                }

                int neg = 0, pos = 0;
                for (int i = 0; i < 8; ++i) (s8[i] < 0.0f) ? ++neg : ++pos;
                if (!(neg > 0 && pos > 0)) continue; // no crossing

                glm::vec3 cellMin = origin + glm::vec3(float(x) * C, float(y) * C, float(z) * C);

                glm::vec3 acc(0.0f);
                int cnt = 0;
                for (int e = 0; e < 12; ++e) {
                    int c0 = kEdgeCorners[e][0];
                    int c1 = kEdgeCorners[e][1];
                    float d0 = s8[c0];
                    float d1 = s8[c1];

                    if ((d0 < 0 && d1 > 0) || (d0 > 0 && d1 < 0)) {
                        glm::vec3 p0 = cellMin + glm::vec3(kCornerOff[c0]) * C;
                        glm::vec3 p1 = cellMin + glm::vec3(kCornerOff[c1]) * C;
                        float t = (std::abs(d0 - d1) > 1e-6f) ? (d0 / (d0 - d1)) : 0.5f;
                        t = std::clamp(t, 0.0f, 1.0f);
                        acc += (p0 * (1.0f - t) + p1 * t);
                        ++cnt;
                    }
                }
                if (cnt == 0) continue;

                CellV& cv = CV[ci(x, y, z)];
                cv.vtx = acc / float(cnt);
                cv.has = true;

                // nearest grid sample index for gradient
                cv.gx = clampi(int(std::round((cv.vtx.x - origin.x) / C)), 0, grid.GX - 1);
                cv.gy = clampi(int(std::round((cv.vtx.y - origin.y) / C)), 0, grid.GY - 1);
                cv.gz = clampi(int(std::round((cv.vtx.z - origin.z) / C)), 0, grid.GZ - 1);
            }
        }
        report(int(double(y + 1) / double(NY) * 60.0));
    }

    // ---- Stage 2: connect neighboring cells into triangles ----
    // Reserve a rough upper bound: each active cell may contribute up to 6 triangles
    outMesh.clear();
    outMesh.vertexData.reserve(size_t(NX) * size_t(NY) * size_t(NZ) * 6 * 3 * 6); // generous
    outMesh.vertexCount = 0;
    outMesh.faceCount = 0;

    auto emitPN = [&](const glm::vec3& p, const glm::vec3& n) {
        outMesh.vertexData.push_back(p.x);
        outMesh.vertexData.push_back(p.y);
        outMesh.vertexData.push_back(p.z);
        outMesh.vertexData.push_back(n.x);
        outMesh.vertexData.push_back(n.y);
        outMesh.vertexData.push_back(n.z);
        };

    auto pushTri = [&](const glm::vec3& a, const glm::vec3& b, const glm::vec3& c,
        const glm::ivec3& ga, const glm::ivec3& gb, const glm::ivec3& gc) {
            glm::vec3 na = normalFromGrid(grid, ga.x, ga.y, ga.z);
            glm::vec3 nb = normalFromGrid(grid, gb.x, gb.y, gb.z);
            glm::vec3 nc = normalFromGrid(grid, gc.x, gc.y, gc.z);

            emitPN(a, na);
            emitPN(b, nb);
            emitPN(c, nc);
            outMesh.vertexCount += 3;
            outMesh.faceCount += 1;
        };

    // 60..100 progress
    for (int y = 0; y < NY; ++y) {
        for (int z = 0; z < NZ; ++z) {
            for (int x = 0; x < NX; ++x) {
                const CellV& c = CV[ci(x, y, z)];
                if (!c.has) continue;

                // +X +Z quad
                if (x + 1 < NX && z + 1 < NZ) {
                    const CellV& cx = CV[ci(x + 1, y, z)];
                    const CellV& cz = CV[ci(x, y, z + 1)];
                    const CellV& cxz = CV[ci(x + 1, y, z + 1)];
                    if (cx.has && cz.has && cxz.has) {
                        const glm::vec3& A = c.vtx;
                        const glm::vec3& B = cx.vtx;
                        const glm::vec3& Cc = cxz.vtx;
                        const glm::vec3& D = cz.vtx;
                        glm::ivec3 gA(c.gx, c.gy, c.gz);
                        glm::ivec3 gB(cx.gx, cx.gy, cx.gz);
                        glm::ivec3 gC(cxz.gx, cxz.gy, cxz.gz);
                        glm::ivec3 gD(cz.gx, cz.gy, cz.gz);
                        pushTri(A, B, Cc, gA, gB, gC);
                        pushTri(A, Cc, D, gA, gC, gD);
                    }
                }
                // +X +Y quad
                if (x + 1 < NX && y + 1 < NY) {
                    const CellV& cx = CV[ci(x + 1, y, z)];
                    const CellV& cy = CV[ci(x, y + 1, z)];
                    const CellV& cxy = CV[ci(x + 1, y + 1, z)];
                    if (cx.has && cy.has && cxy.has) {
                        const glm::vec3& A = c.vtx;
                        const glm::vec3& B = cx.vtx;
                        const glm::vec3& Cc = cxy.vtx;
                        const glm::vec3& D = cy.vtx;
                        glm::ivec3 gA(c.gx, c.gy, c.gz);
                        glm::ivec3 gB(cx.gx, cx.gy, cx.gz);
                        glm::ivec3 gC(cxy.gx, cxy.gy, cxy.gz);
                        glm::ivec3 gD(cy.gx, cy.gy, cy.gz);
                        pushTri(A, B, Cc, gA, gB, gC);
                        pushTri(A, Cc, D, gA, gC, gD);
                    }
                }
                // +Y +Z quad
                if (y + 1 < NY && z + 1 < NZ) {
                    const CellV& cy = CV[ci(x, y + 1, z)];
                    const CellV& cz = CV[ci(x, y, z + 1)];
                    const CellV& cyz = CV[ci(x, y + 1, z + 1)];
                    if (cy.has && cz.has && cyz.has) {
                        const glm::vec3& A = c.vtx;
                        const glm::vec3& B = cy.vtx;
                        const glm::vec3& Cc = cyz.vtx;
                        const glm::vec3& D = cz.vtx;
                        glm::ivec3 gA(c.gx, c.gy, c.gz);
                        glm::ivec3 gB(cy.gx, cy.gy, cy.gz);
                        glm::ivec3 gC(cyz.gx, cyz.gy, cyz.gz);
                        glm::ivec3 gD(cz.gx, cz.gy, cz.gz);
                        pushTri(A, B, Cc, gA, gB, gC);
                        pushTri(A, Cc, D, gA, gC, gD);
                    }
                }
            }
        }
        report(60 + int(double(y + 1) / double(NY) * 40.0));
    }

    report(100);

    if (opt.logOutput) {
        MeshStats st = computeMeshStats(outMesh);
        logger->info("[Mesher] %s", formatMeshingOutputSummary(st).c_str());
    }

    return true;
}
