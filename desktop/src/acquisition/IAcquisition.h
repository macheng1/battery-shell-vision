#pragma once

#include "core/Types.h"

namespace bsv {

// 采集驱动。正式实现应对接相机 SDK、触发和帧缓冲。
// 当前阶段只规定“给出一帧图像”的接口，不包含任何厂商 SDK。
class IAcquisition {
public:
    virtual ~IAcquisition() = default;

    virtual bool loadFile(const QString& path, Frame& frame, QString& error) const = 0;
    virtual ViewKind inferView(const QString& path) const = 0;
};

} // namespace bsv
