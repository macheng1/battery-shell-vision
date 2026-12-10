#include "algorithm/StubAlgorithmService.h"

#include <algorithm>
#include <future>
#include <mutex>

namespace bsv {
namespace {

class StubBranch final : public IAlgorithmBranch {
public:
    StubBranch(BranchId id, QString name, QString summary, bool needsMouth, bool metrology)
        : m_id(id)
        , m_name(std::move(name))
        , m_summary(std::move(summary))
        , m_needsMouth(needsMouth)
        , m_metrology(metrology)
    {
    }

    BranchId id() const override
    {
        return m_id;
    }

    QString name() const override
    {
        return m_name;
    }

    BranchResult run(const InspectionJob& job) const override
    {
        BranchResult result;
        result.id = m_id;
        result.name = m_name;
        result.placeholder = true;

        if (job.forceTimeout) {
            result.timedOut = true;
            result.summary = QStringLiteral("演示占位：模拟超时，本槽位无检测结果");
            return result;
        }

        if (m_metrology) {
            result.summary = m_summary;
            return result;
        }

        const bool missing = m_needsMouth ? job.frames.mouth.isEmpty() : job.frames.side.isEmpty();
        result.inputMissing = missing;
        if (missing) {
            result.summary = QStringLiteral("演示占位：缺少%1图像，槽位未执行")
                                 .arg(m_needsMouth ? QStringLiteral("口部") : QStringLiteral("侧面"));
            return result;
        }

        result.summary = m_summary;
        return result;
    }

private:
    BranchId m_id;
    QString m_name;
    QString m_summary;
    bool m_needsMouth = false;
    bool m_metrology = false;
};

BranchResult failedBranch(const IAlgorithmBranch& branch, const QString& reason)
{
    BranchResult result;
    result.id = branch.id();
    result.name = branch.name();
    result.placeholder = true;
    result.timedOut = true;
    result.summary = QStringLiteral("演示占位：分支异常（%1）").arg(reason);
    return result;
}

} // namespace

StubAlgorithmService::StubAlgorithmService()
{
    m_branches.push_back(std::make_unique<StubBranch>(
        BranchId::A1SandHole,
        QStringLiteral("A1 砂眼/孔洞"),
        QStringLiteral("演示占位：未执行砂眼/孔洞检测"),
        false,
        false));
    m_branches.push_back(std::make_unique<StubBranch>(
        BranchId::A2SideScratch,
        QStringLiteral("A2 外圆划伤/磕碰"),
        QStringLiteral("演示占位：未执行外圆划伤/磕碰检测"),
        false,
        false));
    m_branches.push_back(std::make_unique<StubBranch>(
        BranchId::A2MouthEdge,
        QStringLiteral("A2 口部拉横/毛边"),
        QStringLiteral("演示占位：未执行口部拉横/毛边检测"),
        true,
        false));
    m_branches.push_back(std::make_unique<StubBranch>(
        BranchId::A3Length,
        QStringLiteral("A3 长度测量"),
        QStringLiteral("演示占位：测长通道未接入，无长度值"),
        false,
        true));
}

QList<BranchResult> StubAlgorithmService::runAll(const InspectionJob& job)
{
    QList<BranchResult> results;
    std::mutex mutex;
    std::vector<std::future<void>> tasks;
    tasks.reserve(m_branches.size());

    for (const auto& branch : m_branches) {
        IAlgorithmBranch* raw = branch.get();
        tasks.push_back(std::async(std::launch::async, [raw, &job, &results, &mutex]() {
            BranchResult result;
            try {
                result = raw->run(job);
            } catch (const std::exception& ex) {
                result = failedBranch(*raw, QString::fromUtf8(ex.what()));
            } catch (...) {
                result = failedBranch(*raw, QStringLiteral("未知异常"));
            }
            std::lock_guard<std::mutex> lock(mutex);
            results.push_back(result);
        }));
    }

    for (auto& task : tasks) {
        task.get();
    }

    std::sort(results.begin(), results.end(), [](const BranchResult& left, const BranchResult& right) {
        return static_cast<int>(left.id) < static_cast<int>(right.id);
    });
    return results;
}

} // namespace bsv
