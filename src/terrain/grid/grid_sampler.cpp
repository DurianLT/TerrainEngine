#include "grid_sampler.h"
#include "grid_io.h"
#include <fstream>
#include <algorithm>

static bool fileExists(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    return bool(f);
}

bool sampleFieldToGrid3D(
    const IDensityField& field,
    const GridSpec& spec,
    ScalarGrid3D& outGrid,
    const SampleOptions& opt,
    GridLogger* logger,
    std::string* err
) {
    GridLogger local;
    if (!logger) logger = &local;
    logger->enabled = opt.logEnabled;

    auto report = [&](int v) {
        if (opt.progress) opt.progress->store(std::clamp(v, 0, 100), std::memory_order_relaxed);
        };

    // ---- log input ----
    logger->info("[Sampler] Input Field=%s", field.name());
    if (opt.logFieldDescribe) {
        logger->info("[Sampler] FieldDesc: %s", field.describe().c_str());
    }
    logger->info("[Sampler] Input %s", spec.toString().c_str());

    // ---- cache load ----
    if (opt.useCache && !opt.cachePath.empty() && fileExists(opt.cachePath)) {
        std::string ioerr;
        if (!loadScalarGrid3D(opt.cachePath, outGrid, &ioerr)) {
            if (err) *err = "cache load failed: " + ioerr;
            logger->warn("[Sampler] Cache load failed: %s", ioerr.c_str());
            // fallback to resample
        }
        else {
            logger->info("[Sampler] Loaded cache: %s", opt.cachePath.c_str());
            if (opt.logGridSamples) {
                GridStats st = computeGridStats(outGrid);
                logger->info("[Sampler] Output %s", formatGridOutputSummary(outGrid, st).c_str());
            }
            report(100);
            return true;
        }
    }

    // ---- sampling ----
    outGrid.resizeFromSpec(spec);
    report(0);

    const int GX = outGrid.GX, GY = outGrid.GY, GZ = outGrid.GZ;
    const float C = spec.cell;

    // 0..95 for sampling, 95..100 for stats/cache
    for (int y = 0; y < GY; ++y) {
        for (int z = 0; z < GZ; ++z) {
            for (int x = 0; x < GX; ++x) {
                glm::vec3 p = spec.origin + glm::vec3(float(x) * C, float(y) * C, float(z) * C);
                outGrid.at(x, y, z) = field.eval(p);
            }
        }
        int pct = int((double(y + 1) / double(GY)) * 95.0);
        report(pct);
    }

    // ---- stats ----
    GridStats st = computeGridStats(outGrid);
    if (opt.logGridSamples) {
        logger->info("[Sampler] Output %s", formatGridOutputSummary(outGrid, st).c_str());
    }

    // ---- cache save ----
    if (opt.useCache && opt.writeCache && !opt.cachePath.empty()) {
        std::string ioerr;
        if (!saveScalarGrid3D(opt.cachePath, outGrid, &ioerr)) {
            logger->warn("[Sampler] Cache save failed: %s", ioerr.c_str());
        }
        else {
            logger->info("[Sampler] Saved cache: %s", opt.cachePath.c_str());
        }
    }

    report(100);
    return true;
}
