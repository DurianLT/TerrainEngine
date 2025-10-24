#include "iso_terrain_fast.h"
#include <glm/gtc/noise.hpp>
#include <algorithm>
#include <cmath>

// ---------- 工具 ----------
static float fbm3(const glm::vec3& p, int oct, float lac, float gain) {
    float a = 1.0f, sum = 0.0f;
    glm::vec3 q = p;
    for (int i = 0; i < oct; ++i) {
        sum += a * glm::perlin(q);
        q *= lac; a *= gain;
    }
    return sum;
}
static float ridged3(const glm::vec3& p, int oct, float lac, float gain) {
    float a = 0.5f, sum = 0.0f;
    glm::vec3 q = p;
    for (int i = 0; i < oct; ++i) {
        float n = 1.0f - std::abs(glm::perlin(q));
        sum += n * n * a;
        q *= lac; a *= gain;
    }
    return sum;
}
static float terrace(float h, float scale, float strength) {
    if (strength <= 0.0f) return h;
    float t = std::floor(h / scale + 0.5f) * scale;
    return glm::mix(h, t, glm::clamp(strength, 0.0f, 1.0f));
}
static float cylinderSDF(const glm::vec3& p, const glm::vec3& a, const glm::vec3& b, float r) {
    glm::vec3 pa = p - a, ba = b - a;
    float h = glm::clamp(glm::dot(pa, ba) / glm::dot(ba, ba), 0.0f, 1.0f);
    return glm::length(pa - ba * h) - r;
}

static float densityWS(const IsoParams& P, const glm::vec3& p) {
    float s = 0.05f;
    glm::vec3 q2d = glm::vec3(p.x * s, 0.0f, p.z * s);
    float hRidged = P.mountainAmp * ridged3(q2d, 5, 2.0f, 0.5f);
    float hFbm = 3.0f * fbm3(p * 0.03f, 4, 2.0f, 0.5f);
    float terrainH = P.baseHeight + hRidged + hFbm;
    terrainH = terrace(terrainH, 2.2f, P.terraces);

    float cave = 0.0f;
    {
        float c = glm::simplex(p * 0.08f + glm::vec3(0.0f, 12.3f, 31.7f));
        c = std::abs(c);
        c = glm::smoothstep(0.35f, 0.75f, c); // 0..1
        cave = P.cavesAmp * c;
    }

    float tunnel = 0.0f;
    {
        glm::vec3 aX(-40, 6, 0), bX(40, 6, 0);
        glm::vec3 aZ(0, 6, -40), bZ(0, 6, 40);
        float r = 1.6f;
        float sx = cylinderSDF(p, aX, bX, r);
        float sz = cylinderSDF(p, aZ, bZ, r);
        tunnel = glm::max(0.0f, -glm::min(sx, sz));
    }

    float d = (terrainH - p.y) - (cave + tunnel) * 8.0f;
    return d - P.iso;
}

glm::vec3 terrainColor(const glm::vec3& posWS, const glm::vec3& nrmWS, float snowHeight) {
    float h = posWS.y;
    float slope = 1.0f - glm::clamp(nrmWS.y, 0.0f, 1.0f);
    glm::vec3 soil = glm::vec3(0.38f, 0.26f, 0.16f);
    glm::vec3 rock = glm::vec3(0.42f, 0.40f, 0.38f);
    glm::vec3 grass = glm::vec3(0.24f, 0.52f, 0.23f);
    glm::vec3 snow = glm::vec3(0.94f, 0.94f, 0.97f);

    glm::vec3 base = glm::mix(grass, rock, slope * 0.8f);
    base = glm::mix(soil, base, glm::smoothstep(1.0f, 6.0f, h));
    glm::vec3 top = glm::mix(base, snow, glm::smoothstep(snowHeight - 3.0f, snowHeight + 2.0f, h));
    return top;
}

// ---------- Surface Nets（预计算 S 与梯度） ----------
static const glm::ivec3 kCornerOff[8] = {
    {0,0,0},{1,0,0},{1,1,0},{0,1,0},
    {0,0,1},{1,0,1},{1,1,1},{0,1,1}
};
static const int kEdgeCorners[12][2] = {
    {0,1},{1,2},{2,3},{3,0},
    {4,5},{5,6},{6,7},{7,4},
    {0,4},{1,5},{2,6},{3,7}
};

static glm::vec3 interpZero(const glm::vec3& p0, const glm::vec3& p1, float d0, float d1) {
    float t = (std::abs(d0 - d1) > 1e-6f) ? (d0 / (d0 - d1)) : 0.5f;
    t = glm::clamp(t, 0.0f, 1.0f);
    return glm::mix(p0, p1, t);
}

// 从预计算 S 网格用中心差分估计法线
static glm::vec3 normalFromGrid(const std::vector<float>& S, int GX, int GY, int GZ, int gx, int gy, int gz, float cell) {
    auto gi = [=](int x, int y, int z)->size_t { return (size_t(y) * GZ + z) * GX + x; };
    auto clampi = [&](int v, int lo, int hi) { return std::max(lo, std::min(hi, v)); };
    int xm = clampi(gx - 1, 0, GX - 1), xp = clampi(gx + 1, 0, GX - 1);
    int ym = clampi(gy - 1, 0, GY - 1), yp = clampi(gy + 1, 0, GY - 1);
    int zm = clampi(gz - 1, 0, GZ - 1), zp = clampi(gz + 1, 0, GZ - 1);
    float dx = S[gi(xp, gy, gz)] - S[gi(xm, gy, gz)];
    float dy = S[gi(gx, yp, gz)] - S[gi(gx, ym, gz)];
    float dz = S[gi(gx, gy, zp)] - S[gi(gx, gy, zm)];
    glm::vec3 n(dx, dy, dz);
    float len = glm::length(n);
    return (len > 1e-6f) ? (n / len) : glm::vec3(0, 1, 0);
}

IsoMesh buildIsoSurfaceFast(const IsoParams& P) {
    const int NX = P.nx, NY = P.ny, NZ = P.nz;
    const float C = P.cell;

    // 网格点数量（角点）：(NX+1)*(NY+1)*(NZ+1)
    const int GX = NX + 1, GY = NY + 1, GZ = NZ + 1;

    glm::vec3 origin(-0.5f * NX * C, 0.0f, -0.5f * NZ * C);

    auto gi = [=](int x, int y, int z)->size_t { return (size_t(y) * GZ + z) * GX + x; };

    // 1) 预计算标量场 S
    std::vector<float> S(size_t(GX) * GY * GZ);
    for (int y = 0; y < GY; ++y)
        for (int z = 0; z < GZ; ++z)
            for (int x = 0; x < GX; ++x) {
                glm::vec3 pws = origin + glm::vec3(x * C, y * C, z * C);
                S[gi(x, y, z)] = densityWS(P, pws);
            }

    // 2) 每个 cell 求代表点（平均跨零边的插值点）
    struct CellV { glm::vec3 vtx; bool has = false; int gx = 0, gy = 0, gz = 0; };
    std::vector<CellV> CV(size_t(NX) * NY * NZ);
    auto ci = [=](int x, int y, int z)->size_t { return (size_t(y) * NZ + z) * NX + x; };

    for (int y = 0; y < NY; ++y)
        for (int z = 0; z < NZ; ++z)
            for (int x = 0; x < NX; ++x) {
                float s8[8];
                for (int i = 0; i < 8; ++i) {
                    glm::ivec3 o = kCornerOff[i];
                    s8[i] = S[gi(x + o.x, y + o.y, z + o.z)];
                }
                int neg = 0, pos = 0;
                for (int i = 0; i < 8; ++i) (s8[i] < 0.0f) ? ++neg : ++pos;
                if (!(neg > 0 && pos > 0)) continue;

                glm::vec3 cellMin = origin + glm::vec3(x * C, y * C, z * C);
                glm::vec3 acc(0); int cnt = 0;
                for (int e = 0;e < 12;++e) {
                    int c0 = kEdgeCorners[e][0], c1 = kEdgeCorners[e][1];
                    float d0 = s8[c0], d1 = s8[c1];
                    if ((d0 < 0 && d1>0) || (d0 > 0 && d1 < 0)) {
                        glm::vec3 p0 = cellMin + glm::vec3(kCornerOff[c0]) * C;
                        glm::vec3 p1 = cellMin + glm::vec3(kCornerOff[c1]) * C;
                        acc += interpZero(p0, p1, d0, d1); ++cnt;
                    }
                }
                if (cnt == 0) continue;
                CellV& cv = CV[ci(x, y, z)];
                cv.vtx = acc / float(cnt);
                cv.has = true;
                // 最近的网格点索引（用于从 S 中估计法线）
                cv.gx = std::clamp(int(std::round((cv.vtx.x - origin.x) / C)), 0, GX - 1);
                cv.gy = std::clamp(int(std::round((cv.vtx.y - origin.y) / C)), 0, GY - 1);
                cv.gz = std::clamp(int(std::round((cv.vtx.z - origin.z) / C)), 0, GZ - 1);
            }

    // 3) 连接相邻 cell 构面（+X/+Y/+Z），同时用 S 的中心差分给顶点着色（不再调用 densityWS）
    IsoMesh M;
    M.vertexData.reserve(size_t(NX) * NY * NZ * 6 * 2); // 估计

    auto pushTri = [&](const glm::vec3& a, const glm::vec3& b, const glm::vec3& c,
        const glm::ivec3& ga, const glm::ivec3& gb, const glm::ivec3& gc) {
            glm::vec3 na = normalFromGrid(S, GX, GY, GZ, ga.x, ga.y, ga.z, C);
            glm::vec3 nb = normalFromGrid(S, GX, GY, GZ, gb.x, gb.y, gb.z, C);
            glm::vec3 nc = normalFromGrid(S, GX, GY, GZ, gc.x, gc.y, gc.z, C);
            glm::vec3 ca = terrainColor(a, na, P.baseHeight + 8.0f);
            glm::vec3 cb = terrainColor(b, nb, P.baseHeight + 8.0f);
            glm::vec3 cc = terrainColor(c, nc, P.baseHeight + 8.0f);

            auto emit = [&](const glm::vec3& p, const glm::vec3& col) {
                M.vertexData.push_back(p.x); M.vertexData.push_back(p.y); M.vertexData.push_back(p.z);
                M.vertexData.push_back(col.r); M.vertexData.push_back(col.g); M.vertexData.push_back(col.b);
                };
            emit(a, ca); emit(b, cb); emit(c, cc);
            M.vertexCount += 3; M.faceCount += 1;
        };

    for (int y = 0; y < NY; ++y)
        for (int z = 0; z < NZ; ++z)
            for (int x = 0; x < NX; ++x) {
                const CellV& c = CV[ci(x, y, z)];
                if (!c.has) continue;

                // +X/+Z
                if (x + 1 < NX && z + 1 < NZ) {
                    const CellV& cx = CV[ci(x + 1, y, z)],
                        & cz = CV[ci(x, y, z + 1)],
                        & cxz = CV[ci(x + 1, y, z + 1)];
                    if (cx.has && cz.has && cxz.has) {
                        const glm::vec3& A = c.vtx, & B = cx.vtx, & C = cxz.vtx, & D = cz.vtx;
                        glm::ivec3 gA(c.gx, c.gy, c.gz), gB(cx.gx, cx.gy, cx.gz), gC(cxz.gx, cxz.gy, cxz.gz), gD(cz.gx, cz.gy, cz.gz);
                        pushTri(A, B, C, gA, gB, gC);
                        pushTri(A, C, D, gA, gC, gD);
                    }
                }
                // +X/+Y
                if (x + 1 < NX && y + 1 < NY) {
                    const CellV& cx = CV[ci(x + 1, y, z)],
                        & cy = CV[ci(x, y + 1, z)],
                        & cxy = CV[ci(x + 1, y + 1, z)];
                    if (cx.has && cy.has && cxy.has) {
                        const glm::vec3& A = c.vtx, & B = cx.vtx, & C = cxy.vtx, & D = cy.vtx;
                        glm::ivec3 gA(c.gx, c.gy, c.gz), gB(cx.gx, cx.gy, cx.gz), gC(cxy.gx, cxy.gy, cxy.gz), gD(cy.gx, cy.gy, cy.gz);
                        pushTri(A, B, C, gA, gB, gC);
                        pushTri(A, C, D, gA, gC, gD);
                    }
                }
                // +Y/+Z
                if (y + 1 < NY && z + 1 < NZ) {
                    const CellV& cy = CV[ci(x, y + 1, z)],
                        & cz = CV[ci(x, y, z + 1)],
                        & cyz = CV[ci(x, y + 1, z + 1)];
                    if (cy.has && cz.has && cyz.has) {
                        const glm::vec3& A = c.vtx, & B = cy.vtx, & C = cyz.vtx, & D = cz.vtx;
                        glm::ivec3 gA(c.gx, c.gy, c.gz), gB(cy.gx, cy.gy, cy.gz), gC(cyz.gx, cyz.gy, cyz.gz), gD(cz.gx, cz.gy, cz.gz);
                        pushTri(A, B, C, gA, gB, gC);
                        pushTri(A, C, D, gA, gC, gD);
                    }
                }
            }

    return M;
}
