#pragma once
#include <vector>
#include <cstddef>

// 顶点格式：xyz + normal（指向空气），stride=6 floats
struct IsoMesh {
    std::vector<float> vertexData;
    size_t vertexCount = 0;
    size_t faceCount = 0;

    void clear() {
        vertexData.clear();
        vertexCount = 0;
        faceCount = 0;
    }
};
