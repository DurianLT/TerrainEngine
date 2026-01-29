#pragma once
#include <string>
#include <cstdio>
#include "../grid/scalar_grid3d.h"
#include "iso_mesh.h"

struct MeshingLogger {
    bool enabled = true;
    void info(const char* fmt, ...) const;
    void warn(const char* fmt, ...) const;
};

struct MeshStats {
    float minY = 0.0f;
    float maxY = 0.0f;
    size_t vertexCount = 0;
    size_t faceCount = 0;

    // 简单抽样：第 0 个顶点的 pos/nrm（如果有）
    float p0[3] = { 0,0,0 };
    float n0[3] = { 0,1,0 };
};

MeshStats computeMeshStats(const IsoMesh& m);
std::string formatMeshingInputSummary(const ScalarGrid3D& g, float iso);
std::string formatMeshingOutputSummary(const MeshStats& st);
