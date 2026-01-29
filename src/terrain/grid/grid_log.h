#pragma once

#include <string>
#include <cstdio>
#include "scalar_grid3d.h" // 提供 ScalarGrid3D + GridStats + computeGridStats 声明

// 简单 logger：输出到 stdout/stderr（你也可以改成写文件）
struct GridLogger {
    bool enabled = true;

    void info(const char* fmt, ...) const;
    void warn(const char* fmt, ...) const;
};

// 把“grid 输出摘要”格式化成一行（用于日志）
std::string formatGridOutputSummary(const ScalarGrid3D& g, const GridStats& st);
