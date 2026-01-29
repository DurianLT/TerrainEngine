#pragma once
#include <glm/glm.hpp>
#include <string>
#include "gl_program.h"
#include "mesh_gpu.h"

struct TerrainRenderer {
    GLProgram prog;

    GLint locMVP = -1;
    GLint locModel = -1;
    GLint locNormalMat = -1;

    GLint locMinY = -1;
    GLint locMaxY = -1;

    bool init(std::string* err = nullptr);
    void shutdown();

    void drawMesh(
        const MeshGPU& gpu,
        const glm::mat4& MVP,
        const glm::mat4& M,
        float minY,
        float maxY
    ) const;
};
