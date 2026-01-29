#include "scalar_grid3d.h"

#include <algorithm>
#include <cmath>

// ---------------------------------------------
// ScalarGrid3D
// ---------------------------------------------
void ScalarGrid3D::resizeFromSpec(const GridSpec& s) {
    spec = s;
    GX = spec.nx + 1;
    GY = spec.ny + 1;
    GZ = spec.nz + 1;
    S.assign(size_t(GX) * size_t(GY) * size_t(GZ), 0.0f);
}

// ---------------------------------------------
// GridStats
// 说明：GridStats/computeGridStats 的声明在 scalar_grid3d.h
// 这里给出唯一的定义，供 grid_sampler / grid_io / grid_log 使用。
// ---------------------------------------------
GridStats computeGridStats(const ScalarGrid3D& g) {
    GridStats st;
    st.count = g.S.size();
    if (st.count == 0) return st;

    st.minV = st.maxV = g.S[0];

    double sum = 0.0;
    double sumSq = 0.0;

    for (float v : g.S) {
        st.minV = std::min(st.minV, v);
        st.maxV = std::max(st.maxV, v);
        sum += (double)v;
        sumSq += (double)v * (double)v;
    }

    st.meanV = sum / (double)st.count;
    st.rmsV = std::sqrt(sumSq / (double)st.count);

    // samples (防御：确保 GX/GY/GZ 合法)
    if (g.GX > 0 && g.GY > 0 && g.GZ > 0) {
        st.v000 = g.S[g.idx(0, 0, 0)];

        int cx = std::max(0, g.GX / 2);
        int cy = std::max(0, g.GY / 2);
        int cz = std::max(0, g.GZ / 2);
        cx = std::min(cx, g.GX - 1);
        cy = std::min(cy, g.GY - 1);
        cz = std::min(cz, g.GZ - 1);
        st.vCenter = g.S[g.idx(cx, cy, cz)];

        st.vLast = g.S[g.idx(g.GX - 1, g.GY - 1, g.GZ - 1)];
    }

    return st;
}
