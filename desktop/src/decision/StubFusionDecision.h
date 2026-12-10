#pragma once

#include "decision/IFusionDecision.h"

namespace bsv {

class StubFusionDecision final : public IFusionDecision {
public:
    Decision fuse(const QList<BranchResult>& branches,
                  bool timedOut,
                  const RecipeSnapshot& recipe) const override;
};

} // namespace bsv
