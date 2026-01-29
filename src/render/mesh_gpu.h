#pragma once
#include <glad/glad.h>
#include <cstddef>
#include <string>
#include "../terrain/meshing/iso_mesh.h"

// GPU ²àÍø¸ñ£¨pos+nrm£¬·Ç indexed£¬GL_TRIANGLES£©
struct MeshGPU {
    GLuint vao = 0;
    GLuint vbo = 0;
    GLsizei vertexCount = 0;

    bool upload(const IsoMesh& mesh, std::string* err = nullptr);
    void destroy();
    void draw() const;
};
