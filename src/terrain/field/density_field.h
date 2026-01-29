#pragma once
#include <glm/glm.hpp>
#include <string>

// 统一“数据层/场函数”接口：给定世界坐标 -> 返回标量场值
// 约定：>0 实体（solid），<0 空气（empty）
// 注意：这里叫 Density/SDF 都可以，但输出符号必须统一，供采样/网格化/碰撞共用。
class IDensityField {
public:
    virtual ~IDensityField() = default;
    // 计算标量场
    virtual float eval(const glm::vec3& pWS) const = 0;
    // 可选：方便日志/CSV 记录当前 field 类型
    virtual const char* name() const = 0;
    // 可选：用于调试显示/导出
    virtual std::string describe() const { return name(); }
};
