#include "grid_io.h"
#include <fstream>
#include <cstdint>

static constexpr uint32_t kMagic = 0x44334753; // 'SG3D' little endian
static constexpr uint32_t kVer = 1;

template <class T>
static bool writePod(std::ofstream& f, const T& v) {
    f.write(reinterpret_cast<const char*>(&v), sizeof(T));
    return bool(f);
}
template <class T>
static bool readPod(std::ifstream& f, T& v) {
    f.read(reinterpret_cast<char*>(&v), sizeof(T));
    return bool(f);
}

bool saveScalarGrid3D(const std::string& path, const ScalarGrid3D& g, std::string* err) {
    std::ofstream f(path, std::ios::binary);
    if (!f) { if (err) *err = "open failed"; return false; }

    uint32_t magic = kMagic, ver = kVer;
    if (!writePod(f, magic) || !writePod(f, ver)) { if (err) *err = "write header failed"; return false; }

    int32_t nx = g.spec.nx, ny = g.spec.ny, nz = g.spec.nz;
    float cell = g.spec.cell;
    glm::vec3 origin = g.spec.origin;
    int32_t GX = g.GX, GY = g.GY, GZ = g.GZ;

    if (!writePod(f, nx) || !writePod(f, ny) || !writePod(f, nz)) { if (err) *err = "write dims failed"; return false; }
    if (!writePod(f, cell)) { if (err) *err = "write cell failed"; return false; }
    if (!writePod(f, origin.x) || !writePod(f, origin.y) || !writePod(f, origin.z)) { if (err) *err = "write origin failed"; return false; }
    if (!writePod(f, GX) || !writePod(f, GY) || !writePod(f, GZ)) { if (err) *err = "write G dims failed"; return false; }

    uint64_t count = (uint64_t)g.S.size();
    if (!writePod(f, count)) { if (err) *err = "write count failed"; return false; }
    f.write(reinterpret_cast<const char*>(g.S.data()), std::streamsize(sizeof(float) * g.S.size()));
    if (!f) { if (err) *err = "write data failed"; return false; }

    return true;
}

bool loadScalarGrid3D(const std::string& path, ScalarGrid3D& out, std::string* err) {
    std::ifstream f(path, std::ios::binary);
    if (!f) { if (err) *err = "open failed"; return false; }

    uint32_t magic = 0, ver = 0;
    if (!readPod(f, magic) || !readPod(f, ver)) { if (err) *err = "read header failed"; return false; }
    if (magic != kMagic) { if (err) *err = "bad magic"; return false; }
    if (ver != kVer) { if (err) *err = "unsupported version"; return false; }

    int32_t nx, ny, nz;
    float cell;
    float ox, oy, oz;
    int32_t GX, GY, GZ;

    if (!readPod(f, nx) || !readPod(f, ny) || !readPod(f, nz)) { if (err) *err = "read dims failed"; return false; }
    if (!readPod(f, cell)) { if (err) *err = "read cell failed"; return false; }
    if (!readPod(f, ox) || !readPod(f, oy) || !readPod(f, oz)) { if (err) *err = "read origin failed"; return false; }
    if (!readPod(f, GX) || !readPod(f, GY) || !readPod(f, GZ)) { if (err) *err = "read G dims failed"; return false; }

    uint64_t count = 0;
    if (!readPod(f, count)) { if (err) *err = "read count failed"; return false; }

    GridSpec spec;
    spec.nx = nx; spec.ny = ny; spec.nz = nz;
    spec.cell = cell;
    spec.origin = glm::vec3(ox, oy, oz);

    out.resizeFromSpec(spec);

    if (out.GX != GX || out.GY != GY || out.GZ != GZ) {
        if (err) *err = "grid dims mismatch";
        return false;
    }
    if (out.S.size() != (size_t)count) {
        if (err) *err = "count mismatch";
        return false;
    }

    f.read(reinterpret_cast<char*>(out.S.data()), std::streamsize(sizeof(float) * out.S.size()));
    if (!f) { if (err) *err = "read data failed"; return false; }

    return true;
}
