#include "pipeline/InspectionPipeline.h"

#include <QDateTime>

#include <chrono>
#include <exception>

namespace bsv {
namespace {

TraceRecord makeRecord(const InspectionReport& report, const InspectionJob& job)
{
    TraceRecord record;
    record.workpieceId = report.workpieceId;
    record.timestampIso = QDateTime::currentDateTime().toString(Qt::ISODateWithMs);
    record.verdict = report.decision.verdict;
    record.placeholder = report.decision.placeholder;
    record.timedOut = report.decision.timedOut;
    record.defectClassText = report.decision.defectClassText;
    record.lengthText = report.decision.lengthText;
    record.recipeId = job.recipe.loaded ? job.recipe.id : QStringLiteral("未加载");
    record.note = report.decision.note;
    return record;
}

} // namespace

InspectionPipeline::InspectionPipeline(IAlgorithmService& algorithm,
                                       IFusionDecision& decision,
                                       IPlcGateway& plc,
                                       IResultStore& store)
    : m_algorithm(algorithm)
    , m_decision(decision)
    , m_plc(plc)
    , m_store(store)
{
}

InspectionReport InspectionPipeline::run(const InspectionJob& job)
{
    InspectionReport report;
    report.workpieceId = job.frames.workpieceId.isEmpty()
                             ? QStringLiteral("WP-UNKNOWN")
                             : job.frames.workpieceId;
    report.timestampText = QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"));
    report.logs << QStringLiteral("流水线：工件 %1 开始（框架桩）").arg(report.workpieceId);

    const bool hasSide = !job.frames.side.isEmpty();
    const bool hasMouth = !job.frames.mouth.isEmpty();
    report.logs << QStringLiteral("采集：侧面 %1，口部 %2（文件桩，无相机 SDK）")
                       .arg(hasSide ? QStringLiteral("已加载") : QStringLiteral("缺失"),
                            hasMouth ? QStringLiteral("已加载") : QStringLiteral("缺失"));

    QList<BranchResult> branches;
    bool algoFailed = false;
    QString algoError;
    const auto started = std::chrono::steady_clock::now();
    try {
        branches = m_algorithm.runAll(job);
    } catch (const std::exception& ex) {
        algoFailed = true;
        algoError = QString::fromUtf8(ex.what());
    } catch (...) {
        algoFailed = true;
        algoError = QStringLiteral("未知异常");
    }
    const auto elapsedMs = std::chrono::duration_cast<std::chrono::milliseconds>(
                               std::chrono::steady_clock::now() - started)
                               .count();

    bool branchTimeout = false;
    for (const BranchResult& branch : branches) {
        if (branch.timedOut) {
            branchTimeout = true;
        }
        report.logs << QStringLiteral("算法：%1 — %2").arg(branch.name, branch.summary);
    }
    if (algoFailed) {
        report.logs << QStringLiteral("算法：执行失败（%1），按未检处理").arg(algoError);
    }

    const bool deadlineExceeded = elapsedMs > job.timeoutMs;
    const bool timedOut = job.forceTimeout || branchTimeout || deadlineExceeded || algoFailed;
    if (job.forceTimeout) {
        report.logs << QStringLiteral("时序：模拟超时。禁止默认 OK");
    } else if (deadlineExceeded || algoFailed) {
        report.logs << QStringLiteral("时序：未在预算内完成（耗时 %1 ms，预算 %2 ms）。禁止默认 OK")
                           .arg(elapsedMs)
                           .arg(job.timeoutMs);
    } else {
        report.logs << QStringLiteral("时序：分支返回耗时 %1 ms。设计示意预算约 250 ms，当前桩不考核节拍")
                           .arg(elapsedMs);
    }

    Decision decision = m_decision.fuse(branches, timedOut, job.recipe);
    if (decision.defectClassText.isEmpty()) {
        decision.defectClassText = QStringLiteral("未分级（演示占位）");
    }
    if (decision.lengthText.isEmpty()) {
        decision.lengthText = QStringLiteral("—（演示占位）");
    }
    enforceInterlocks(decision, job, timedOut, hasSide, hasMouth);

    report.decision = decision;
    report.branches = branches;
    report.logs << QStringLiteral("判决：%1。%2").arg(verdictText(decision.verdict), decision.note);

    report.plc = m_plc.publish(decision);
    if (report.plc.verdict == Verdict::Ok && (decision.timedOut || decision.verdict != Verdict::Ok)) {
        report.plc.verdict = Verdict::Ng;
        report.plc.alarm = true;
        report.plc.message += QStringLiteral(" 流水线拒绝向 PLC 写出 OK。");
    }
    report.logs << report.plc.message;

    QString traceError;
    report.traced = m_store.append(makeRecord(report, job), traceError);
    report.traceCount = m_store.count();
    report.logs << (report.traced
                        ? QStringLiteral("追溯：已写入内存桩，累计 %1 条，未上送 MES").arg(report.traceCount)
                        : QStringLiteral("追溯：写入失败（%1）").arg(traceError));
    return report;
}

void InspectionPipeline::enforceInterlocks(Decision& decision,
                                           const InspectionJob& job,
                                           bool timedOut,
                                           bool hasSide,
                                           bool hasMouth) const
{
    if (timedOut) {
        decision.timedOut = true;
    }

    QStringList reasons;
    if (decision.timedOut) {
        reasons << QStringLiteral("超时未完成，禁止默认 OK");
    }
    if (decision.placeholder) {
        reasons << QStringLiteral("结果为演示占位");
    }
    if (!job.recipe.loaded) {
        reasons << QStringLiteral("配方未加载，禁止生产放行");
    }
    if (!hasSide || !hasMouth) {
        reasons << QStringLiteral("侧面或口部图像缺失");
    }
    if (reasons.isEmpty()) {
        return;
    }

    if (decision.verdict == Verdict::Ok) {
        decision.verdict = Verdict::Ng;
        decision.interlockCorrected = true;
        decision.note = QStringLiteral("联锁纠正：%1，已改为 NG。").arg(reasons.join(QStringLiteral("；")))
                        + decision.note;
        return;
    }

    if ((!hasSide || !hasMouth) && !decision.note.contains(QStringLiteral("图像缺失"))) {
        decision.note += QStringLiteral(" 侧面或口部图像缺失，不能放行。");
    }
}

} // namespace bsv
