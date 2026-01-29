#include "physics/mesh_ccd.h"

#include <algorithm>
#include <cmath>
#include <numeric>

#include <glm/gtc/epsilon.hpp>

static inline glm::vec3 vmin3(const glm::vec3& a, const glm::vec3& b) { return glm::min(a, b); }
static inline glm::vec3 vmax3(const glm::vec3& a, const glm::vec3& b) { return glm::max(a, b); }

void MeshCCD::buildTrisFromPosNrm(std::vector<Tri>& tris, const std::vector<float>& vertexData, size_t vertexCount) {
    tris.clear();
    if (vertexCount < 3) return;
    tris.reserve(vertexCount / 3);

    // vertex layout: pos.xyz, nrm.xyz  (6 floats per vertex)
    // triangles: sequential triplets
    const size_t stride = 6;

    for (size_t i = 0; i + 2 < vertexCount; i += 3) {
        auto readPos = [&](size_t vi) -> glm::vec3 {
            size_t base = vi * stride;
            return glm::vec3(vertexData[base + 0], vertexData[base + 1], vertexData[base + 2]);
            };

        glm::vec3 a = readPos(i + 0);
        glm::vec3 b = readPos(i + 1);
        glm::vec3 c = readPos(i + 2);

        Tri t;
        t.a = a; t.b = b; t.c = c;
        glm::vec3 e0 = b - a;
        glm::vec3 e1 = c - a;

        glm::vec3 n = glm::cross(e0, e1);
        float nlen = glm::length(n);
        if (nlen < 1e-10f) {
            // degenerate: still keep, but give some default normal to avoid NaN
            t.n = glm::vec3(0, 1, 0);
        }
        else {
            t.n = n / nlen;
        }

        t.centroid = (a + b + c) * (1.0f / 3.0f);

        // outward edge normals in triangle plane: cross(faceNormal, edgeDir)
        auto edgeOutNormal = [&](const glm::vec3& p0, const glm::vec3& p1) -> glm::vec3 {
            glm::vec3 e = p1 - p0;
            float el = glm::length(e);
            if (el < 1e-10f) return glm::vec3(0);
            glm::vec3 nn = glm::cross(t.n, e / el);
            float nl = glm::length(nn);
            if (nl < 1e-10f) return glm::vec3(0);
            return nn / nl;
            };
        t.n0 = edgeOutNormal(a, b);
        t.n1 = edgeOutNormal(b, c);
        t.n2 = edgeOutNormal(c, a);

        t.mn = vmin3(vmin3(a, b), c);
        t.mx = vmax3(vmax3(a, b), c);

        tris.push_back(t);
    }
}

int MeshCCD::buildBVHRecursive(std::vector<BVHNode>& nodes, std::vector<int>& idx,
    const std::vector<Tri>& tris, int start, int count)
{
    BVHNode node;
    node.start = start;
    node.count = count;
    node.mn = glm::vec3(1e30f);
    node.mx = glm::vec3(-1e30f);

    for (int i = 0; i < count; ++i) {
        const Tri& t = tris[idx[start + i]];
        node.mn = glm::min(node.mn, t.mn);
        node.mx = glm::max(node.mx, t.mx);
    }

    int me = (int)nodes.size();
    nodes.push_back(node);

    if (count <= 8) return me;

    glm::vec3 extent = node.mx - node.mn;
    int axis = (extent.x > extent.y && extent.x > extent.z) ? 0 : (extent.y > extent.z ? 1 : 2);
    int mid = start + count / 2;

    std::nth_element(idx.begin() + start, idx.begin() + mid, idx.begin() + start + count,
        [&](int ia, int ib) {
            return tris[ia].centroid[axis] < tris[ib].centroid[axis];
        });

    int L = buildBVHRecursive(nodes, idx, tris, start, mid - start);
    int R = buildBVHRecursive(nodes, idx, tris, mid, start + count - mid);

    nodes[me].left = L;
    nodes[me].right = R;
    return me;
}

void MeshCCD::buildFromTrianglesPosNrm(const std::vector<float>& vertexData, size_t vertexCount) {
    buildTrisFromPosNrm(tris_, vertexData, vertexCount);

    idx_.resize(tris_.size());
    std::iota(idx_.begin(), idx_.end(), 0);

    nodes_.clear();
    nodes_.reserve(tris_.size() * 2);

    root_ = -1;
    if (!idx_.empty()) {
        root_ = buildBVHRecursive(nodes_, idx_, tris_, 0, (int)idx_.size());
    }
}

bool MeshCCD::aabbHitSweptSphere(const glm::vec3& bmin, const glm::vec3& bmax,
    const glm::vec3& p0, const glm::vec3& p1, float r)
{
    glm::vec3 mn = bmin - glm::vec3(r);
    glm::vec3 mx = bmax + glm::vec3(r);
    glm::vec3 d = p1 - p0;

    float tmin = 0.f, tmax = 1.f;
    for (int a = 0; a < 3; ++a) {
        if (std::abs(d[a]) < 1e-8f) {
            if (p0[a] < mn[a] || p0[a] > mx[a]) return false;
        }
        else {
            float ood = 1.0f / d[a];
            float t1 = (mn[a] - p0[a]) * ood;
            float t2 = (mx[a] - p0[a]) * ood;
            if (t1 > t2) std::swap(t1, t2);
            tmin = std::max(tmin, t1);
            tmax = std::min(tmax, t2);
            if (tmin > tmax) return false;
        }
    }
    return true;
}

bool MeshCCD::solveQuad01(float a, float b, float c, float& t) {
    float disc = b * b - 4 * a * c;
    if (disc < 0) return false;
    float s = std::sqrt(disc);
    float t0 = (-b - s) / (2 * a);
    float t1 = (-b + s) / (2 * a);
    if (t0 > t1) std::swap(t0, t1);
    if (t0 >= 0.f && t0 <= 1.f) { t = t0; return true; }
    if (t1 >= 0.f && t1 <= 1.f) { t = t1; return true; }
    return false;
}

bool MeshCCD::pointInTriHalfspace(const Tri& T, const glm::vec3& p) {
    // inside if all edge halfspaces satisfied
    if (glm::dot(T.n0, p - T.a) <= 0.f &&
        glm::dot(T.n1, p - T.b) <= 0.f &&
        glm::dot(T.n2, p - T.c) <= 0.f) return true;
    return false;
}

bool MeshCCD::toiSphereFace(const Tri& T, const glm::vec3& p0, const glm::vec3& v,
    float r, float& t, glm::vec3& normal, glm::vec3& contact)
{
    float dist0 = glm::dot(T.n, p0 - T.a);
    float vd = glm::dot(T.n, v);
    if (std::abs(vd) < 1e-8f) return false;

    // consider both sides: distance to plane = +-r
    for (int sgn = -1; sgn <= 1; sgn += 2) {
        float target = -sgn * r;
        float tt = (target - dist0) / vd;
        if (tt < 0.f || tt > 1.f) continue;

        glm::vec3 pc = p0 + v * tt - T.n * (float)sgn * r; // sphere surface contact point on plane
        if (pointInTriHalfspace(T, pc)) {
            t = tt;
            normal = (sgn > 0) ? T.n : -T.n;
            contact = pc;
            return true;
        }
    }
    return false;
}

bool MeshCCD::toiSphereSegment(const glm::vec3& p0, const glm::vec3& v,
    const glm::vec3& s0, const glm::vec3& s1,
    float r, float& t, glm::vec3& normal, glm::vec3& contact)
{
    // Same heuristic from your main: sample candidate u values, solve quadratic for each fixed u
    glm::vec3 s = s1 - s0;

    float A = glm::dot(v, v);
    float C = glm::dot(s, s);
    if (A < 1e-12f || C < 1e-12f) return false;

    float B = -2.0f * glm::dot(v, s);

    glm::vec3 w0 = p0 - s0;
    float D = 2.0f * glm::dot(v, w0);
    float E = -2.0f * glm::dot(s, w0);
    float F = glm::dot(w0, w0) - r * r;

    auto u_of_t = [&](float tt) -> float {
        return glm::clamp((-(B * tt + E)) / (2.0f * C), 0.0f, 1.0f);
        };

    bool hit = false;
    float bestT = 1e9f;
    glm::vec3 bestN(0, 1, 0), bestC(0);

    auto test_fixed_u = [&](float u) {
        float qa = A;
        float qb = (B * u + D);
        float qc = (C * u * u + E * u + F);
        float rt;
        if (std::abs(qa) < 1e-12f) return;
        if (solveQuad01(qa, qb, qc, rt)) {
            glm::vec3 ps = p0 + v * rt;
            glm::vec3 ss = s0 + s * u;
            glm::vec3 n = ps - ss;
            float L = glm::length(n);
            if (L > 1e-7f) n /= L; else n = glm::vec3(0, 1, 0);
            if (rt < bestT) { bestT = rt; bestN = n; bestC = ss; hit = true; }
        }
        };

    test_fixed_u(0.0f);
    test_fixed_u(1.0f);

    for (int i = 0; i <= 16; ++i) {
        float tt = i / 16.f;
        float u = u_of_t(tt);
        test_fixed_u(u);
    }

    if (hit) { t = bestT; normal = bestN; contact = bestC; return true; }
    return false;
}

void MeshCCD::queryBVH(int nodeIdx,
    const glm::vec3& p0, const glm::vec3& p1, float r,
    std::vector<int>& outTris) const
{
    const BVHNode& nd = nodes_[nodeIdx];
    if (!aabbHitSweptSphere(nd.mn, nd.mx, p0, p1, r)) return;

    if (nd.left < 0) {
        for (int i = 0; i < nd.count; ++i) outTris.push_back(idx_[nd.start + i]);
        return;
    }

    queryBVH(nd.left, p0, p1, r, outTris);
    queryBVH(nd.right, p0, p1, r, outTris);
}

SweepHitMesh MeshCCD::sweepSphere(const glm::vec3& p0, const glm::vec3& delta, float r) const {
    SweepHitMesh out;
    if (glm::dot(delta, delta) < 1e-12f) return out;
    if (root_ < 0 || nodes_.empty() || tris_.empty()) return out;

    glm::vec3 v = delta;
    glm::vec3 p1 = p0 + v;

    std::vector<int> cands;
    cands.reserve(128);
    queryBVH(root_, p0, p1, r, cands);

    float bestT = 1.0001f;
    glm::vec3 bestN(0, 1, 0), bestP(0);
    int bestI = -1;

    for (int ti : cands) {
        const Tri& T = tris_[ti];

        float t; glm::vec3 n, c;

        if (toiSphereFace(T, p0, v, r, t, n, c)) {
            if (t >= 0.f && t <= 1.f && t < bestT) {
                bestT = t; bestN = n; bestP = c; bestI = ti;
            }
        }

        // edges
        auto trySeg = [&](const glm::vec3& s0, const glm::vec3& s1) {
            float tt; glm::vec3 nn, cc;
            if (toiSphereSegment(p0, v, s0, s1, r, tt, nn, cc)) {
                if (tt >= 0.f && tt <= 1.f && tt < bestT) {
                    bestT = tt; bestN = nn; bestP = cc; bestI = ti;
                }
            }
            };
        trySeg(T.a, T.b);
        trySeg(T.b, T.c);
        trySeg(T.c, T.a);
    }

    if (bestI >= 0) {
        out.hit = true;
        out.toi = bestT;
        out.normal = glm::normalize(bestN);
        out.point = bestP;
        out.tri = bestI;
    }
    return out;
}
