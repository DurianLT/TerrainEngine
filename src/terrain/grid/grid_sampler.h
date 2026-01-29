#pragma once
#include "../field/density_field.h"
#include "scalar_grid3d.h"
#include "grid_log.h"
#include <atomic>
#include <string>

struct SampleOptions {
    bool useCache = false;             // 允许读写缓存
    bool writeCache = true;            // useCache=true 时，若没有缓存则写入
    std::string cachePath;             // e.g. "cache_SG3D.bin"

    bool logEnabled = true;            // 输出日志
    bool logFieldDescribe = true;      // 输出 field.describe()
    bool logGridSamples = true;        // 输出统计与几个样本点

    // 可选进度条（0..100）
    std::atomic<int>* progress = nullptr;
};

// 采样：把场 eval(p) 离散成 ScalarGrid3D
// 如果 useCache=true 且 cachePath 存在，会直接 load，而不会重新采样
bool sampleFieldToGrid3D(
    const IDensityField& field,
    const GridSpec& spec,
    ScalarGrid3D& outGrid,
    const SampleOptions& opt,
    GridLogger* logger = nullptr,
    std::string* err = nullptr
);
