#include "iso_terrain.h"
#include <glm/gtc/noise.hpp>
#include <glm/gtc/constants.hpp>
#include <cmath>
#include <unordered_map>

// ----------- 密度场：山体 + 洞穴 + 多层台阶 + 圆柱隧道 -----------

static float hash11(unsigned x) {
    x ^= x * 0x27d4eb2d;
    return (x & 0xffffff) / float(0x1000000);
}

// 多频噪声（ridged + fbm 混合）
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

// 圆柱隧道的 SDF（半径 r，沿着 z 轴举例）
static float cylinderSDF(const glm::vec3& p, const glm::vec3& a, const glm::vec3& b, float r) {
    // 线段 ab，点 p 到线段的最近距离 - r
    glm::vec3 pa = p - a, ba = b - a;
    float h = glm::clamp(glm::dot(pa, ba) / glm::dot(ba, ba), 0.0f, 1.0f);
    return glm::length(pa - ba * h) - r;
}

// 台阶层理函数：把高度拉向分层台面（0~1 控制强度）
static float terrace(float h, float scale, float strength) {
    if (strength <= 0.0f) return h;
    float t = std::floor(h / scale + 0.5f) * scale; // 最近层面
    return glm::mix(h, t, glm::clamp(strength, 0.0f, 1.0f));
}

// 核心：世界坐标点 p 的密度值（<0 在“空洞/空气”，>0 在“固体/土石”）
// 我们定义 density = terrainHeight - y - caves - tunnels (+ terraces tweak)
static float densityWS(const IsoParams& P, const glm::vec3& p) {
    // 基础山体（xy 的低频 ridged，叠加一点 3D fbm）
    float s = 0.05f; // 空间尺度（越小越平缓）
    glm::vec3 q2d = glm::vec3(p.x * s, 0.0f, p.z * s);
    float hRidged = P.mountainAmp * ridged3(q2d, 5, 2.0f, 0.5f); // 山体轮廓
    float hFbm = 3.0f * fbm3(p * 0.03f, 4, 2.0f, 0.5f);       // 表面粗糙
    float terrainH = P.baseHeight + hRidged + hFbm;

    // 多层台阶
    terrainH = terrace(terrainH, 2.2f, P.terraces);

    // 洞穴（3D 噪声挖空，阈值化）
    float cave = 0.0f;
    {
        float c = glm::simplex(p * 0.08f + glm::vec3(0.0f, 12.3f, 31.7f));
        c = std::abs(c);
        c = glm::smoothstep(0.35f, 0.75f, c); // 0..1
        cave = P.cavesAmp * c;                // 强度
    }

    // 两条十字隧道（示例）：一条东西向，一条南北向
    float tunnel = 0.0f;
    {
        glm::vec3 aX(-40, 6, 0), bX(40, 6, 0);
        glm::vec3 aZ(0, 6, -40), bZ(0, 6, 40);
        float r = 1.6f;
        float sx = cylinderSDF(p, aX, bX, r);
        float sz = cylinderSDF(p, aZ, bZ, r);
        // SDF < 0 表示在隧道内部，转为“需要挖掉的量”，取负部分的幅值
        tunnel = glm::max(0.0f, -glm::min(sx, sz)); // 交集：两条都保留
        tunnel *= 1.0f; // 强度
    }

    // density: 地形高度 - 实际 y - 空洞
    float d = terrainH - p.y - (cave + tunnel) * 8.0f;
    return d - P.iso;
}

// 估计法线 = grad(density)
glm::vec3 estimateNormal(const IsoParams& P, const glm::vec3& pws) {
    const float e = 0.5f * P.cell;
    float dx = densityWS(P, pws + glm::vec3(e, 0, 0)) - densityWS(P, pws - glm::vec3(e, 0, 0));
    float dy = densityWS(P, pws + glm::vec3(0, e, 0)) - densityWS(P, pws - glm::vec3(0, e, 0));
    float dz = densityWS(P, pws + glm::vec3(0, 0, e)) - densityWS(P, pws - glm::vec3(0, 0, e));
    glm::vec3 n(dx, dy, dz);
    float len = glm::length(n);
    return (len > 1e-6f) ? n / len : glm::vec3(0, 1, 0);
}

// 简单着色：基于高度 & 坡度
glm::vec3 terrainColor(const glm::vec3&, const glm::vec3& nrmWS, float) {
    glm::vec3 lightDir = glm::normalize(glm::vec3(0.4f, 1.0f, 0.6f));
    float shade = glm::clamp(glm::dot(nrmWS, lightDir), 0.0f, 1.0f);
    float base = 0.3f + 0.7f * shade; // 保持不太暗
    return glm::vec3(base);
}



// --------------------- Surface Nets ---------------------

struct SNCell {
    // 8 角点密度值
    float s[8];
    // cell 内插得到的代表点（世界坐标）
    glm::vec3 vtx = glm::vec3(0);
    bool hasSurface = false;
};

// 角点序号 -> 偏移
static const glm::ivec3 kCornerOff[8] = {
    {0,0,0},{1,0,0},{1,1,0},{0,1,0},
    {0,0,1},{1,0,1},{1,1,1},{0,1,1}
};

// 12 条边两端角点（用于线性插值找零交点）
static const int kEdgeCorners[12][2] = {
    {0,1},{1,2},{2,3},{3,0},
    {4,5},{5,6},{6,7},{7,4},
    {0,4},{1,5},{2,6},{3,7}
};

// 在一条边上做线性插值（返回世界坐标）
static glm::vec3 interpZero(const IsoParams& P, const glm::vec3& p0, const glm::vec3& p1, float d0, float d1) {
    float t = (std::abs(d0 - d1) > 1e-6f) ? (d0 / (d0 - d1)) : 0.5f;
    t = glm::clamp(t, 0.0f, 1.0f);
    return glm::mix(p0, p1, t);
}

// 计算一个 cell 的代表点：平均所有跨零边的插值点（可替换为 QEF 更精确）
static void computeCellVertex(const IsoParams& P, const glm::vec3& cellMin, const float s[8], glm::vec3& outV) {
    int cnt = 0;
    glm::vec3 acc(0);
    // 12 边检查符号变化
    for (int e = 0; e < 12; ++e) {
        int c0 = kEdgeCorners[e][0], c1 = kEdgeCorners[e][1];
        float d0 = s[c0], d1 = s[c1];
        if ((d0 < 0.0f && d1 > 0.0f) || (d0 > 0.0f && d1 < 0.0f)) {
            glm::vec3 p0 = cellMin + glm::vec3(kCornerOff[c0]) * P.cell;
            glm::vec3 p1 = cellMin + glm::vec3(kCornerOff[c1]) * P.cell;
            acc += interpZero(P, p0, p1, d0, d1);
            ++cnt;
        }
    }
    if (cnt > 0) outV = acc / float(cnt); else outV = cellMin + glm::vec3(0.5f * P.cell);
}

// 主过程：生成顶点（每 cell 一个）+ 连接相邻 cell 构面
IsoMesh buildIsoSurface(const IsoParams& P) {
    const int NX = P.nx, NY = P.ny, NZ = P.nz;
    const float C = P.cell;

    // 区域原点（把地形放在世界中心周围）
    glm::vec3 origin = glm::vec3(-0.5f * NX * C, 0.0f, -0.5f * NZ * C);

    // 先为每个 cell 采样 8 个角点密度，并计算代表点
    std::vector<SNCell> cells(size_t(NX) * NY * NZ);
    auto idx = [=](int x, int y, int z) { return (size_t(y) * NZ + z) * NX + x; };

    for (int y = 0; y < NY; ++y)
        for (int z = 0; z < NZ; ++z)
            for (int x = 0; x < NX; ++x) {
                SNCell& c = cells[idx(x, y, z)];
                // 角点采样
                for (int i = 0; i < 8; ++i) {
                    glm::ivec3 off = kCornerOff[i];
                    glm::vec3 pws =
                        origin + glm::vec3((x + off.x) * C, (y + off.y) * C, (z + off.z) * C);
                    c.s[i] = densityWS(P, pws);
                }
                // 判断是否穿越等值面（角点符号不全同）
                int neg = 0, pos = 0;
                for (int i = 0; i < 8; ++i) { (c.s[i] < 0.0f) ? ++neg : ++pos; }
                c.hasSurface = (neg > 0 && pos > 0);
                if (c.hasSurface) {
                    glm::vec3 cellMin = origin + glm::vec3(x * C, y * C, z * C);
                    computeCellVertex(P, cellMin, c.s, c.vtx);
                }
            }

    // 连接相邻 cell：对每个 cell，和 +X、+Y、+Z 邻居构四边形（再拆三角）
    IsoMesh M;
    M.vertexData.reserve(size_t(NX) * NY * NZ * 6 * 4);

    auto pushTri = [&](const glm::vec3& a, const glm::vec3& b, const glm::vec3& c) {
        glm::vec3 na = estimateNormal(P, a);
        glm::vec3 nb = estimateNormal(P, b);
        glm::vec3 nc = estimateNormal(P, c);
        glm::vec3 ca = terrainColor(a, na, P.baseHeight + 8.0f);
        glm::vec3 cb = terrainColor(b, nb, P.baseHeight + 8.0f);
        glm::vec3 cc = terrainColor(c, nc, P.baseHeight + 8.0f);

        auto emit = [&](const glm::vec3& p, const glm::vec3& col) {
            M.vertexData.push_back(p.x);
            M.vertexData.push_back(p.y);
            M.vertexData.push_back(p.z);
            M.vertexData.push_back(col.r);
            M.vertexData.push_back(col.g);
            M.vertexData.push_back(col.b);
            };
        emit(a, ca); emit(b, cb); emit(c, cc);
        M.vertexCount += 3;
        M.faceCount += 1;
        };

    for (int y = 0; y < NY; ++y)
        for (int z = 0; z < NZ; ++z)
            for (int x = 0; x < NX; ++x) {
                const SNCell& c = cells[idx(x, y, z)];
                if (!c.hasSurface) continue;

                // 三个方向的邻居
                if (x + 1 < NX) {
                    const SNCell& n = cells[idx(x + 1, y, z)];
                    if (n.hasSurface) {
                        // 四边形 (c.vtx, n.vtx, n_y.vtx, c_y.vtx) 这样的环需要一致次序；
                        // Surface Nets 的经典做法：对每条网格边分别建面。这里简化：只连 x/z/y 三条正向。
                        // 具体连法：和 +Z 邻居、+Y 邻居组成两个三角。

                        // +Z
                        if (z + 1 < NZ) {
                            const SNCell& cz = cells[idx(x, y, z + 1)];
                            const SNCell& nz = cells[idx(x + 1, y, z + 1)];
                            if (cz.hasSurface && nz.hasSurface) {
                                // 组四边形 (c, n, nz, cz) 并拆成两个三角
                                const glm::vec3& A = c.vtx, & B = n.vtx, & C = nz.vtx, & D = cz.vtx;
                                // 保持一致绕序（这里简单用两三角）
                                pushTri(A, B, C);
                                pushTri(A, C, D);
                            }
                        }
                        // +Y
                        if (y + 1 < NY) {
                            const SNCell& cy = cells[idx(x, y + 1, z)];
                            const SNCell& ny = cells[idx(x + 1, y + 1, z)];
                            if (cy.hasSurface && ny.hasSurface) {
                                const glm::vec3& A = c.vtx, & B = n.vtx, & C = ny.vtx, & D = cy.vtx;
                                pushTri(A, B, C);
                                pushTri(A, C, D);
                            }
                        }
                    }
                }
                // 还可以加与 +Z、+Y 的其他组合（此处已覆盖足量连通，常见实现也在边维度上做一次性遍历）
            }

    return M;
}
