#include "terrain/terrain_async.h"

#include <algorithm>
#include <cstdio>

bool TerrainAsync::initGL() {
    if (vao != 0 || vbo != 0) return true;

    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);

    if (!vao || !vbo) {
        // 极端情况下创建失败
        if (vao) glDeleteVertexArrays(1, &vao);
        if (vbo) glDeleteBuffers(1, &vbo);
        vao = 0; vbo = 0;
        return false;
    }

    vertexCount = 0;
    minY = 0.0f; maxY = 1.0f;
    faceCount = 0;
    return true;
}

void TerrainAsync::startJob() {
    // 清状态
    done = false;
    failedFlag = false;
    progressPct.store(0);
    errorMsg.clear();
    stagingMesh.clear();
    faceCount = 0;
    vertexCount = 0;
    minY = 0.0f; maxY = 1.0f;

    // 如果旧线程还在，先 join
    joinWorker();

    // 如果 params 没初始化过，这里给一套默认值（你可以换成外面 setParams）
    // 这套默认值和你 main 里之前一致
    if (params.nx == 0) {
        params.nx = 80; params.ny = 48; params.nz = 80;
        params.cell = 0.6f;
        params.baseHeight = 16.0f;
        params.mountainAmp = 12.0f;
        params.cavesAmp = 0.70f;
        params.terraces = 0.35f;
    }

    startThreadUnsafe();
}

bool TerrainAsync::isReadyToUpload() const {
    return done.load() && !failedFlag.load() && !stagingMesh.empty() && vertexCount > 0 && vao != 0 && vbo != 0;
}

bool TerrainAsync::uploadToGPU() {
    if (!isReadyToUpload()) return false;

    // 1) 统计高度范围
    computeMinMaxYFrom(stagingMesh, minY, maxY);

    // 2) staging -> cpuMesh（保留给物理/CCD），并把 cpuMesh 上传 GPU
    cpuMeshData = stagingMesh;  // 保留一份（后续 Step 4.2 用它构 BVH）
    // stagingMesh 之后会清空（满足接口）

    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER,
        cpuMeshData.size() * sizeof(float),
        cpuMeshData.data(),
        GL_STATIC_DRAW);

    // layout(location=0) vec3 aPos
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(float) * 6, (void*)0);

    // layout(location=1) vec3 aNrm
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(float) * 6, (void*)(sizeof(float) * 3));

    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);

    // 3) 清空 staging（按你要求）
    stagingMesh.clear();
    stagingMesh.shrink_to_fit();

    return true;
}

void TerrainAsync::shutdown() {
    joinWorker();

    if (vao) glDeleteVertexArrays(1, &vao);
    if (vbo) glDeleteBuffers(1, &vbo);
    vao = 0; vbo = 0;

    stagingMesh.clear();
    cpuMeshData.clear();
    stagingMesh.shrink_to_fit();
    cpuMeshData.shrink_to_fit();

    vertexCount = 0;
    faceCount = 0;
    minY = 0.0f; maxY = 1.0f;

    done = false;
    failedFlag = false;
    progressPct.store(0);
    errorMsg.clear();
}

void TerrainAsync::startThreadUnsafe() {
    worker = std::thread([this]() {
        try {
            IsoMesh mesh = buildIsoSurfaceFastProgress(params, &progressPct);

            faceCount = mesh.faceCount;
            vertexCount = (GLsizei)mesh.vertexCount;
            stagingMesh.swap(mesh.vertexData);
        }
        catch (const std::exception& e) {
            failedFlag = true;
            errorMsg = e.what();
        }
        done = true;
        });
}

void TerrainAsync::joinWorker() {
    if (worker.joinable()) {
        worker.join();
    }
}

void TerrainAsync::computeMinMaxYFrom(const std::vector<float>& v, float& outMinY, float& outMaxY) const {
    // vertex layout: pos(3) + nrm(3) => stride 6
    if (v.empty()) { outMinY = 0.0f; outMaxY = 1.0f; return; }

    bool first = true;
    for (std::size_t i = 0; i + 1 < v.size(); i += 6) {
        float y = v[i + 1];
        if (first) { outMinY = outMaxY = y; first = false; }
        else {
            outMinY = std::min(outMinY, y);
            outMaxY = std::max(outMaxY, y);
        }
    }
    if (first) { outMinY = 0.0f; outMaxY = 1.0f; }
}
