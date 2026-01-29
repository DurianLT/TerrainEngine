#pragma once
#include "scalar_grid3d.h"
#include <string>

// 二进制格式（简单、稳定）：
// [magic 'SG3D'][version u32]
// [nx,ny,nz int32][cell float][origin vec3 float]
// [GX,GY,GZ int32]
// [S data float * (GX*GY*GZ)]
bool saveScalarGrid3D(const std::string& path, const ScalarGrid3D& g, std::string* err = nullptr);
bool loadScalarGrid3D(const std::string& path, ScalarGrid3D& out, std::string* err = nullptr);
