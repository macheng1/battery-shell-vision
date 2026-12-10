#pragma once

#include "trace/IResultStore.h"

namespace bsv {

class StubResultStore final : public IResultStore {
public:
    bool append(const TraceRecord& record, QString& error) override;
    int count() const override;

private:
    QList<TraceRecord> m_records;
};

} // namespace bsv
