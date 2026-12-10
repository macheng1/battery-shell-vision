#pragma once

#include "algorithm/IAlgorithmService.h"

#include <memory>
#include <vector>

namespace bsv {

// 四路演示占位。不读取缺陷，不换算毫米，不声称达到尺寸规格。
class StubAlgorithmService final : public IAlgorithmService {
public:
    StubAlgorithmService();

    QList<BranchResult> runAll(const InspectionJob& job) override;

private:
    std::vector<std::unique_ptr<IAlgorithmBranch>> m_branches;
};

} // namespace bsv
