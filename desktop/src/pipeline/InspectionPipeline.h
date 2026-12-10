#pragma once

#include "algorithm/IAlgorithmService.h"
#include "decision/IFusionDecision.h"
#include "plc/IPlcGateway.h"
#include "trace/IResultStore.h"

namespace bsv {

// 在线流水线的框架编排：算法槽位 → 融合判决 → 联锁 → PLC 桩 → 追溯桩。
// 采集由 HMI 先装入帧。本类不打开相机，也不发真实总线报文。
class InspectionPipeline {
public:
    InspectionPipeline(IAlgorithmService& algorithm,
                       IFusionDecision& decision,
                       IPlcGateway& plc,
                       IResultStore& store);

    InspectionReport run(const InspectionJob& job);

private:
    void enforceInterlocks(Decision& decision,
                           const InspectionJob& job,
                           bool timedOut,
                           bool hasSide,
                           bool hasMouth) const;

    IAlgorithmService& m_algorithm;
    IFusionDecision& m_decision;
    IPlcGateway& m_plc;
    IResultStore& m_store;
};

} // namespace bsv
