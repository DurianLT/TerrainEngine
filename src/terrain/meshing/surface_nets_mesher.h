#pragma once
#include "../grid/scalar_grid3d.h"
#include "iso_mesh.h"
#include "meshing_log.h"
#include <atomic>
#include <string>

struct SurfaceNetsOptions {
    float iso = 0.0f;                 // 等值面阈值：S - iso = 0
    bool  logEnabled = true;
    bool  logInput = true;
    bool  logOutput = true;
    std::atomic<int>* progress = nullptr; // 0..100
};

class SurfaceNetsMesher {
public:
    // 输入：ScalarGrid3D（grid points） 输出：IsoMesh（pos+nrm triangles）
    // 返回 false 表示输入不合法或生成失败（err 给原因）
    static bool build(
        const ScalarGrid3D& grid,
        IsoMesh& outMesh,
        const SurfaceNetsOptions& opt,
        MeshingLogger* logger = nullptr,
        std::string* err = nullptr
    );
};
