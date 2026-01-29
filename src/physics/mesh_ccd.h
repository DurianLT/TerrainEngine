#pragma once
#include <vector>
#include <cstddef>

#include <glm/glm.hpp>

struct SweepHitMesh {
    bool hit = false;
    float toi = 1.0f;            // [0,1]
    glm::vec3 normal{ 0, 1, 0 };   // hit normal (unit)
    glm::vec3 point{ 0 };         // contact point (on triangle/edge)
    int tri = -1;               // triangle index
};

struct MeshCCD {
    void buildFromTrianglesPosNrm(const std::vector<float>& vertexData, size_t vertexCount);
    SweepHitMesh sweepSphere(const glm::vec3& p0, const glm::vec3& delta, float r) const;

private:
    struct Tri {
        glm::vec3 a, b, c;
        glm::vec3 n;
        glm::vec3 n0, n1, n2;   // edge outward normals (in plane)
        glm::vec3 centroid;
        glm::vec3 mn, mx;
    };

    struct BVHNode {
        glm::vec3 mn, mx;
        int left = -1, right = -1;
        int start = 0, count = 0;  // leaf range in idx
    };

private:
    std::vector<Tri> tris_;
    std::vector<int> idx_;
    std::vector<BVHNode> nodes_;
    int root_ = -1;

private:
    static void buildTrisFromPosNrm(std::vector<Tri>& tris, const std::vector<float>& vertexData, size_t vertexCount);
    static int buildBVHRecursive(std::vector<BVHNode>& nodes, std::vector<int>& idx,
        const std::vector<Tri>& tris, int start, int count);

    static bool aabbHitSweptSphere(const glm::vec3& bmin, const glm::vec3& bmax,
        const glm::vec3& p0, const glm::vec3& p1, float r);

    static bool solveQuad01(float a, float b, float c, float& t);
    static bool pointInTriHalfspace(const Tri& T, const glm::vec3& p);

    static bool toiSphereFace(const Tri& T, const glm::vec3& p0, const glm::vec3& v,
        float r, float& t, glm::vec3& normal, glm::vec3& contact);

    static bool toiSphereSegment(const glm::vec3& p0, const glm::vec3& v,
        const glm::vec3& s0, const glm::vec3& s1,
        float r, float& t, glm::vec3& normal, glm::vec3& contact);

    void queryBVH(int nodeIdx,
        const glm::vec3& p0, const glm::vec3& p1, float r,
        std::vector<int>& outTris) const;
};
