#pragma once

#include "core/Types.h"

namespace bsv {

// 单路算法槽位。四路并行，互不替代。
class IAlgorithmBranch {
public:
    virtual ~IAlgorithmBranch() = default;

    virtual BranchId id() const = 0;
    virtual QString name() const = 0;
    virtual BranchResult run(const InspectionJob& job) const = 0;
};

// 预处理与算法服务。正式实现做展开、检测和计量；此处只定义调度接口。
class IAlgorithmService {
public:
    virtual ~IAlgorithmService() = default;

    virtual QList<BranchResult> runAll(const InspectionJob& job) = 0;
};

} // namespace bsv
