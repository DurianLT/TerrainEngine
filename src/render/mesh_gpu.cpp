#include "mesh_gpu.h"

bool MeshGPU::upload(const IsoMesh& mesh, std::string* err) {
    if (mesh.vertexCount == 0 || mesh.vertexData.empty()) {
        if (err) *err = "MeshGPU::upload: empty mesh";
        vertexCount = 0;
        return false;
    }

    if (!vao) glGenVertexArrays(1, &vao);
    if (!vbo) glGenBuffers(1, &vbo);

    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);

    glBufferData(GL_ARRAY_BUFFER,
        (GLsizeiptr)(mesh.vertexData.size() * sizeof(float)),
        mesh.vertexData.data(),
        GL_STATIC_DRAW);

    // layout(location=0) vec3 pos
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(float) * 6, (void*)0);

    // layout(location=1) vec3 nrm
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(float) * 6, (void*)(sizeof(float) * 3));

    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);

    vertexCount = (GLsizei)mesh.vertexCount;
    return true;
}

void MeshGPU::destroy() {
    if (vbo) { glDeleteBuffers(1, &vbo); vbo = 0; }
    if (vao) { glDeleteVertexArrays(1, &vao); vao = 0; }
    vertexCount = 0;
}

void MeshGPU::draw() const {
    if (!vao || vertexCount <= 0) return;
    glBindVertexArray(vao);
    glDrawArrays(GL_TRIANGLES, 0, vertexCount);
    glBindVertexArray(0);
}
