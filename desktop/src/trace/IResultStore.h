#pragma once

#include "core/Types.h"

namespace bsv {

// 数据与追溯。正式实现写本地库并按批次上送 MES。
// 当前只保存结果记录，不上送。
class IResultStore {
public:
    virtual ~IResultStore() = default;

    virtual bool append(const TraceRecord& record, QString& error) = 0;
    virtual int count() const = 0;
};

} // namespace bsv
