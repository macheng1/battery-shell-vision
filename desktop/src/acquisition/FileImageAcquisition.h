#pragma once

#include "acquisition/IAcquisition.h"

namespace bsv {

// 文件桩：从本地图片读取一帧。不是工业相机。
class FileImageAcquisition final : public IAcquisition {
public:
    bool loadFile(const QString& path, Frame& frame, QString& error) const override;
    ViewKind inferView(const QString& path) const override;
};

} // namespace bsv
