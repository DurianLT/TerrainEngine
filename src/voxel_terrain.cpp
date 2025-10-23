#include "voxel_terrain.h"

#include <algorithm>
#include <array>
#include <cmath>

// 这里只需要基础运算，glm::mix/normalize 等均来自 <glm/glm.hpp>。

namespace {

    struct FaceDefinition {
        glm::ivec3 neighborOffset;
        glm::vec3 normal;
        std::array<glm::vec3, 4> corners;
    };

    constexpr std::array<int, 6> kTriangleIndices{ 0, 1, 2, 0, 2, 3 };

    glm::vec3 baseColorFor(VoxelType type) {
        switch (type) {
        case VoxelType::Bedrock: return glm::vec3(0.42f, 0.40f, 0.38f);
        case VoxelType::Soil:    return glm::vec3(0.38f, 0.26f, 0.16f);
        case VoxelType::Support: return glm::vec3(0.67f, 0.63f, 0.47f);
        default:                 return glm::vec3(0.0f);
        }
    }

    glm::vec3 accentColor(VoxelType type, const glm::vec3& normal, const glm::vec3& baseColor) {
        if (type == VoxelType::Soil && normal.y > 0.5f) {
            // 顶部用一点植被的颜色，强调多层结构的最上层。
            return glm::mix(baseColor, glm::vec3(0.24f, 0.52f, 0.23f), 0.55f);
        }
        return baseColor;
    }

} // namespace

VoxelChunk::VoxelChunk(int sizeX, int sizeY, int sizeZ)
    : mSizeX(sizeX)
    , mSizeY(sizeY)
    , mSizeZ(sizeZ)
    , mData(std::max(1, sizeX* sizeY* sizeZ), VoxelType::Empty) {
}

bool VoxelChunk::inBounds(int x, int y, int z) const {
    return x >= 0 && x < mSizeX &&
        y >= 0 && y < mSizeY &&
        z >= 0 && z < mSizeZ;
}

std::size_t VoxelChunk::index(int x, int y, int z) const {
    return static_cast<std::size_t>((y * mSizeZ + z) * mSizeX + x);
}

void VoxelChunk::set(int x, int y, int z, VoxelType type) {
    if (!inBounds(x, y, z)) {
        return;
    }
    mData[index(x, y, z)] = type;
}

VoxelType VoxelChunk::get(int x, int y, int z) const {
    if (!inBounds(x, y, z)) {
        return VoxelType::Empty;
    }
    return mData[index(x, y, z)];
}

glm::vec3 defaultChunkOrigin(const VoxelChunk& chunk) {
    return glm::vec3(-0.5f * static_cast<float>(chunk.sizeX()),
        0.0f,
        -0.5f * static_cast<float>(chunk.sizeZ()));
}

VoxelMesh buildVoxelMesh(const VoxelChunk& chunk, const glm::vec3& origin) {
    static const std::array<FaceDefinition, 6> kFaces{ {
            // +X
            FaceDefinition{ { 1, 0, 0 }, { 1, 0, 0 }, {
                glm::vec3(1, 0, 0), glm::vec3(1, 1, 0), glm::vec3(1, 1, 1), glm::vec3(1, 0, 1) } },
                // -X
                FaceDefinition{ { -1, 0, 0 }, { -1, 0, 0 }, {
                    glm::vec3(0, 0, 1), glm::vec3(0, 1, 1), glm::vec3(0, 1, 0), glm::vec3(0, 0, 0) } },
                    // +Y
                    FaceDefinition{ { 0, 1, 0 }, { 0, 1, 0 }, {
                        glm::vec3(0, 1, 1), glm::vec3(1, 1, 1), glm::vec3(1, 1, 0), glm::vec3(0, 1, 0) } },
                        // -Y
                        FaceDefinition{ { 0, -1, 0 }, { 0, -1, 0 }, {
                            glm::vec3(0, 0, 0), glm::vec3(1, 0, 0), glm::vec3(1, 0, 1), glm::vec3(0, 0, 1) } },
                            // +Z
                            FaceDefinition{ { 0, 0, 1 }, { 0, 0, 1 }, {
                                glm::vec3(1, 0, 1), glm::vec3(1, 1, 1), glm::vec3(0, 1, 1), glm::vec3(0, 0, 1) } },
                                // -Z
                                FaceDefinition{ { 0, 0, -1 }, { 0, 0, -1 }, {
                                    glm::vec3(0, 0, 0), glm::vec3(0, 1, 0), glm::vec3(1, 1, 0), glm::vec3(1, 0, 0) } },
                            } };

    VoxelMesh mesh;
    mesh.vertexData.reserve(static_cast<std::size_t>(chunk.sizeX()) * chunk.sizeY() * chunk.sizeZ() * 6 * 6);

    const glm::vec3 lightDir = glm::normalize(glm::vec3(0.4f, 1.2f, 0.6f));

    for (int y = 0; y < chunk.sizeY(); ++y) {
        for (int z = 0; z < chunk.sizeZ(); ++z) {
            for (int x = 0; x < chunk.sizeX(); ++x) {
                VoxelType type = chunk.get(x, y, z);
                if (type == VoxelType::Empty) {
                    continue;
                }

                ++mesh.solidVoxelCount;

                const glm::vec3 baseColor = baseColorFor(type);

                for (const FaceDefinition& face : kFaces) {
                    if (chunk.get(x + face.neighborOffset.x,
                        y + face.neighborOffset.y,
                        z + face.neighborOffset.z) != VoxelType::Empty) {
                        continue;
                    }

                    ++mesh.faceCount;

                    glm::vec3 color = accentColor(type, face.normal, baseColor);
                    float shade = glm::clamp(glm::dot(face.normal, lightDir), 0.0f, 1.0f);
                    shade = 0.55f + 0.45f * shade;
                    color *= shade;

                    for (int idx : kTriangleIndices) {
                        const glm::vec3 corner = face.corners[static_cast<std::size_t>(idx)];
                        const glm::vec3 position = origin + glm::vec3(x, y, z) + corner;

                        mesh.vertexData.push_back(position.x);
                        mesh.vertexData.push_back(position.y);
                        mesh.vertexData.push_back(position.z);
                        mesh.vertexData.push_back(color.r);
                        mesh.vertexData.push_back(color.g);
                        mesh.vertexData.push_back(color.b);
                    }

                    mesh.vertexCount += 6; // 每个面由 2 个三角形组成，共 6 个顶点。
                }
            }
        }
    }

    return mesh;
}

VoxelChunk createDemoChunk() {
    constexpr int kSizeX = 32;
    constexpr int kSizeY = 16;
    constexpr int kSizeZ = 32;

    VoxelChunk chunk(kSizeX, kSizeY, kSizeZ);

    // 1. 创建基础地形：一个柔和的丘陵。
    for (int x = 0; x < kSizeX; ++x) {
        for (int z = 0; z < kSizeZ; ++z) {
            float fx = (static_cast<float>(x) - kSizeX * 0.5f) / static_cast<float>(kSizeX);
            float fz = (static_cast<float>(z) - kSizeZ * 0.5f) / static_cast<float>(kSizeZ);
            float hill = 4.0f
                + 3.2f * std::exp(-4.5f * (fx * fx + fz * fz))
                + 1.6f * std::sin(static_cast<float>(x) * 0.35f)
                * std::cos(static_cast<float>(z) * 0.28f);
            int height = static_cast<int>(std::round(hill));
            height = std::clamp(height, 2, kSizeY - 2);

            for (int y = 0; y <= height; ++y) {
                const VoxelType type = (y == height) ? VoxelType::Soil : VoxelType::Bedrock;
                chunk.set(x, y, z, type);
            }
        }
    }

    // 2. 挖出一个较大的椭球形洞穴，留下顶部地表。
    const glm::vec3 cavernCenter(kSizeX * 0.5f, 5.0f, kSizeZ * 0.5f);
    const glm::vec3 cavernRadius(kSizeX * 0.32f, 3.2f, kSizeZ * 0.32f);

    for (int x = 0; x < kSizeX; ++x) {
        for (int y = 0; y < kSizeY; ++y) {
            for (int z = 0; z < kSizeZ; ++z) {
                glm::vec3 pos(static_cast<float>(x) + 0.5f,
                    static_cast<float>(y) + 0.5f,
                    static_cast<float>(z) + 0.5f);
                glm::vec3 local = (pos - cavernCenter) / cavernRadius;
                float dist = glm::dot(local, local);
                if (dist < 1.0f) {
                    chunk.set(x, y, z, VoxelType::Empty);
                }
            }
        }
    }

    // 3. 打通下层隧道。
    for (int x = 3; x < kSizeX - 3; ++x) {
        for (int z = 6; z <= 10; ++z) {
            for (int y = 1; y <= 3; ++y) {
                chunk.set(x, y, z, VoxelType::Empty);
            }
        }
    }

    for (int y = 0; y < kSizeY; ++y) {
        chunk.set(4, y, 8, VoxelType::Empty); // 竖井连接到地表。
    }

    // 4. 挖空洞穴中央区域，为高架通道预留空间。
    constexpr int walkwayY = 6;
    for (int x = 5; x < kSizeX - 5; ++x) {
        for (int z = 11; z < kSizeZ - 11; ++z) {
            for (int y = 2; y < walkwayY; ++y) {
                chunk.set(x, y, z, VoxelType::Empty);
            }
        }
    }

    // 5. 搭建十字形的高架通道。
    auto buildWalkway = [&](int x0, int x1, int z0, int z1) {
        for (int x = x0; x <= x1; ++x) {
            for (int z = z0; z <= z1; ++z) {
                chunk.set(x, walkwayY, z, VoxelType::Support);
            }
        }
        };

    buildWalkway(6, kSizeX - 7, 15, 17);
    buildWalkway(kSizeX / 2 - 1, kSizeX / 2 + 1, 12, kSizeZ - 13);

    // 保证通道上方有足够空间。
    for (int x = 5; x < kSizeX - 5; ++x) {
        for (int z = 11; z < kSizeZ - 11; ++z) {
            for (int y = walkwayY + 1; y < walkwayY + 3 && y < kSizeY; ++y) {
                chunk.set(x, y, z, VoxelType::Empty);
            }
        }
    }

    // 6. 加一些支撑柱，让结构更立体。
    const std::array<glm::ivec3, 4> pillars{ {
        { 8, 0, 15 }, { kSizeX - 9, 0, 17 }, { 12, 0, kSizeZ - 13 }, { kSizeX - 13, 0, 13 }
    } };

    for (const glm::ivec3& pillar : pillars) {
        for (int y = 0; y <= walkwayY; ++y) {
            chunk.set(pillar.x, y, pillar.z, VoxelType::Support);
        }
    }

    // 7. 在洞穴上方保留一些凸出的岩架，展示悬空结构。
    for (int x = 10; x < kSizeX - 10; ++x) {
        for (int z = 9; z < 13; ++z) {
            chunk.set(x, 9, z, VoxelType::Bedrock);
        }
    }

    return chunk;
} 