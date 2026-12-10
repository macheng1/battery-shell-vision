#pragma once

#include "core/Types.h"

namespace bsv {

// 配方。正式实现按料号加载阈值、ROI、曝光和模型版本。
// 未加载配方时禁止把工件按合格放行。
class IRecipeProvider {
public:
    virtual ~IRecipeProvider() = default;

    virtual RecipeSnapshot current() const = 0;
};

} // namespace bsv
