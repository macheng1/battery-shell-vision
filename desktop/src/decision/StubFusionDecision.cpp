#include "decision/StubFusionDecision.h"

namespace bsv {

Decision StubFusionDecision::fuse(const QList<BranchResult>& branches,
                                  bool timedOut,
                                  const RecipeSnapshot& recipe) const
{
    Q_UNUSED(branches);
    Q_UNUSED(recipe);

    Decision decision;
    decision.placeholder = true;
    decision.timedOut = timedOut;
    // 桩没有完成真实检测，未检不放行。这里不是缺陷分级。
    decision.verdict = Verdict::Ng;
    decision.defectClassText = QStringLiteral("未分级（演示占位）");
    decision.lengthText = QStringLiteral("—（演示占位）");

    if (timedOut) {
        decision.note = QStringLiteral(
            "演示占位。超时未完成判决，禁止默认 OK，结果为 NG。"
            "未做缺陷分级。目标规格 A1 0.3 mm×0.3 mm、A2 宽 ≥0.2 mm 且长 ≥0.5 mm、"
            "A3 精度 0.1 mm 均未执行，不能作为检出率 ≥98%、误剔率 ≤2% 的验收依据。");
        return decision;
    }

    decision.note = QStringLiteral(
        "演示占位。四路算法均为桩，配方未作为生产配方加载，未检不按合格放行，结果为 NG。"
        "缺陷未分级，长度未测量。"
        "目标规格 A1 0.3 mm×0.3 mm、A2 宽 ≥0.2 mm 且长 ≥0.5 mm、A3 精度 0.1 mm 均未执行，"
        "不能作为检出率 ≥98%、误剔率 ≤2% 的验收依据。");
    return decision;
}

} // namespace bsv
