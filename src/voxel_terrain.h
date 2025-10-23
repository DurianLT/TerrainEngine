#pragma once

#include <cstdint>
#include <cstddef>
#include <vector>

#include <glm/glm.hpp>

// 基础体素类型。空体素不会生成几何体。
enum class VoxelType : std::uint8_t {
    Empty = 0,
    Bedrock,
    Soil,
    Support,
};

// 一块简单的体素数据，采用固定尺寸的三维网格。
class VoxelChunk {
public:
    VoxelChunk(int sizeX, int sizeY, int sizeZ);

    int sizeX() const { return mSizeX; }
    int sizeY() const { return mSizeY; }
    int sizeZ() const { return mSizeZ; }

    bool inBounds(int x, int y, int z) const;

    void set(int x, int y, int z, VoxelType type);
    VoxelType get(int x, int y, int z) const;

    const std::vector<VoxelType>& rawData() const { return mData; }

private:
    int mSizeX = 0;
    int mSizeY = 0;
    int mSizeZ = 0;
    std::vector<VoxelType> mData;

    std::size_t index(int x, int y, int z) const;
};

// CPU 端生成的网格数据：位置 + 颜色，共 6 个 float。
struct VoxelMesh {
    std::vector<float> vertexData;
    std::size_t vertexCount = 0;
    std::size_t faceCount = 0;
    std::size_t solidVoxelCount = 0;
};

// 默认把体素块的原点放在 XZ 中心、Y=0 的位置，方便围绕原点查看。
glm::vec3 defaultChunkOrigin(const VoxelChunk& chunk);

// 将体素数据烘焙成用于渲染的三角网格。
VoxelMesh buildVoxelMesh(const VoxelChunk& chunk, const glm::vec3& origin);

// 生成一个演示用的体素块，包含洞穴、隧道与高架通道。
VoxelChunk createDemoChunk();

