#pragma once

#include "core/Types.h"

namespace bsv {

// 判决与业务。相位一只输出 OK/NG，不输出缺陷等级。
// 超时、未检、缺图、配方未加载都不得当成 OK。流水线还会再做一次联锁。
class IFusionDecision {
public:
    virtual ~IFusionDecision() = default;

    virtual Decision fuse(const QList<BranchResult>& branches,
                          bool timedOut,
                          const RecipeSnapshot& recipe) const = 0;
};

} // namespace bsv
