#include "trace/StubResultStore.h"

namespace bsv {

bool StubResultStore::append(const TraceRecord& record, QString& error)
{
    if (record.workpieceId.isEmpty()) {
        error = QStringLiteral("缺少工件 ID");
        return false;
    }
    m_records.push_back(record);
    error.clear();
    return true;
}

int StubResultStore::count() const
{
    return m_records.size();
}

} // namespace bsv
