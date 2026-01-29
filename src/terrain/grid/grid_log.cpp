#include "grid_log.h"

#include <cstdarg>
#include <cstdio>
#include <sstream>

void GridLogger::info(const char* fmt, ...) const {
    if (!enabled) return;
    std::va_list args;
    va_start(args, fmt);
    std::vfprintf(stdout, fmt, args);
    std::fprintf(stdout, "\n");
    va_end(args);
}

void GridLogger::warn(const char* fmt, ...) const {
    if (!enabled) return;
    std::va_list args;
    va_start(args, fmt);
    std::vfprintf(stderr, fmt, args);
    std::fprintf(stderr, "\n");
    va_end(args);
}

std::string formatGridOutputSummary(const ScalarGrid3D& g, const GridStats& st) {
    std::ostringstream oss;
    oss << "ScalarGrid3D{GX=" << g.GX << ",GY=" << g.GY << ",GZ=" << g.GZ
        << ", count=" << st.count
        << ", min=" << st.minV
        << ", max=" << st.maxV
        << ", mean=" << st.meanV
        << ", rms=" << st.rmsV
        << ", samples=[v000=" << st.v000
        << ", vCenter=" << st.vCenter
        << ", vLast=" << st.vLast << "]}";
    return oss.str();
}
