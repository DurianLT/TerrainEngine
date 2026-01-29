#pragma once
#include <glm/glm.hpp>
#include <string>
#include <sstream>

struct GridSpec {
    int nx = 64, ny = 32, nz = 64;      // cell counts
    float cell = 1.0f;                  // cell size
    glm::vec3 origin = glm::vec3(0.0f); // world origin of grid corner (0,0,0)

    // sample grid dims (corners)
    int gx() const { return nx + 1; }
    int gy() const { return ny + 1; }
    int gz() const { return nz + 1; }

    std::string toString() const {
        std::ostringstream oss;
        oss << "GridSpec{nx=" << nx << ", ny=" << ny << ", nz=" << nz
            << ", cell=" << cell
            << ", origin=(" << origin.x << "," << origin.y << "," << origin.z << ")}";
        return oss.str();
    }
};
