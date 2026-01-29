#pragma once
#include <atomic>
#include <cstddef>
#include <string>
#include <thread>
#include <vector>

#include <glad/glad.h>

#include "iso_terrain_fast.h" // IsoParams, IsoMesh, buildIsoSurfaceFastProgress

// TerrainAsync:
// - initGL(): 主线程创建 VAO/VBO
// - startJob(): 开线程生成 mesh（CPU）
// - isReadyToUpload(): done && !failed && staging有数据
// - uploadToGPU(): 主线程上传 staging -> GPU，并清空 staging（但保留一份 cpuMesh 供物理）
// - shutdown(): 线程 join + 释放 GPU 资源
struct TerrainAsync {
    // --- 生命周期 ---
    bool initGL();
    void startJob();
    bool isReadyToUpload() const;
    bool uploadToGPU();   // 上传并清空 staging
    void shutdown();

    // --- 可选：参数配置（你也可以直接改 defaults()） ---
    void setParams(const IsoParams& p) { params = p; }
    const IsoParams& getParams() const { return params; }

    // --- 状态查询 ---
    bool isDone()   const { return done.load(); }
    bool failed()   const { return failedFlag.load(); }
    int  progress() const { return progressPct.load(); }
    const std::string& error() const { return errorMsg; }

    // --- 数据访问 ---
    const std::vector<float>& staging() const { return stagingMesh; }   // 注意：upload 后会清空
    const std::vector<float>& cpuMesh() const { return cpuMeshData; }   // upload 后仍保留（用于物理/CCD）

    // --- 供渲染/物理读取（按你要求暴露） ---
    GLuint vao = 0;
    GLsizei vertexCount = 0;
    float minY = 0.0f, maxY = 1.0f;
    std::size_t faceCount = 0;

private:
    GLuint vbo = 0;

    // job线程
    std::thread worker;
    std::atomic<bool> done{ false };
    std::atomic<bool> failedFlag{ false };
    std::atomic<int>  progressPct{ 0 }; // 0..100
    std::string errorMsg;

    // 生成出来的 staging（CPU -> GPU 的临时缓冲）
    std::vector<float> stagingMesh;

    // 上传后保留的 CPU mesh（用于 CCD / BVH / 采样等）
    std::vector<float> cpuMeshData;

    // iso 参数（CPU job 要用）
    IsoParams params{};

private:
    void startThreadUnsafe();
    void joinWorker();
    void computeMinMaxYFrom(const std::vector<float>& v, float& outMinY, float& outMaxY) const;
};
