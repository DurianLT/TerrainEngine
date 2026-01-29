#include "meshing_log.h"
#include <cstdarg>
#include <algorithm>
#include <sstream>

void MeshingLogger::info(const char* fmt, ...) const {
    if (!enabled) return;
    std::va_list args;
    va_start(args, fmt);
    std::vfprintf(stdout, fmt, args);
    std::fprintf(stdout, "\n");
    va_end(args);
}
void MeshingLogger::warn(const char* fmt, ...) const {
    if (!enabled) return;
    std::va_list args;
    va_start(args, fmt);
    std::vfprintf(stderr, fmt, args);
    std::fprintf(stderr, "\n");
    va_end(args);
}

MeshStats computeMeshStats(const IsoMesh& m) {
    MeshStats st;
    st.vertexCount = m.vertexCount;
    st.faceCount = m.faceCount;
    if (m.vertexCount == 0 || m.vertexData.size() < 6) return st;

    st.minY = st.maxY = m.vertexData[1];
    for (size_t i = 0; i + 5 < m.vertexData.size(); i += 6) {
        float y = m.vertexData[i + 1];
        st.minY = std::min(st.minY, y);
        st.maxY = std::max(st.maxY, y);
    }

    st.p0[0] = m.vertexData[0];
    st.p0[1] = m.vertexData[1];
    st.p0[2] = m.vertexData[2];
    st.n0[0] = m.vertexData[3];
    st.n0[1] = m.vertexData[4];
    st.n0[2] = m.vertexData[5];
    return st;
}

std::string formatMeshingInputSummary(const ScalarGrid3D& g, float iso) {
    std::ostringstream oss;
    oss << "MeshingInput{"
        << "GX=" << g.GX << ",GY=" << g.GY << ",GZ=" << g.GZ
        << ", cells=(" << g.spec.nx << "," << g.spec.ny << "," << g.spec.nz << ")"
        << ", cell=" << g.spec.cell
        << ", origin=(" << g.spec.origin.x << "," << g.spec.origin.y << "," << g.spec.origin.z << ")"
        << ", iso=" << iso
        << "}";
    return oss.str();
}

std::string formatMeshingOutputSummary(const MeshStats& st) {
    std::ostringstream oss;
    oss << "MeshingOutput{"
        << "verts=" << st.vertexCount
        << ", faces=" << st.faceCount
        << ", y=[" << st.minY << "," << st.maxY << "]"
        << ", p0=(" << st.p0[0] << "," << st.p0[1] << "," << st.p0[2] << ")"
        << ", n0=(" << st.n0[0] << "," << st.n0[1] << "," << st.n0[2] << ")"
        << "}";
    return oss.str();
}
