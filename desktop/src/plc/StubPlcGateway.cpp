#include "plc/StubPlcGateway.h"

namespace bsv {

PlcPublishResult StubPlcGateway::publish(const Decision& decision)
{
    PlcPublishResult result;
    result.connected = false;
    result.verdict = decision.verdict;
    result.alarm = decision.timedOut || decision.verdict == Verdict::Ng;

    // 通信层自身也不接受“超时写成 OK”。
    if (decision.timedOut && decision.verdict == Verdict::Ok) {
        result.verdict = Verdict::Ng;
        result.alarm = true;
        result.message = QStringLiteral("通信桩：拒绝把超时写成 OK，改为 NG 并报警。未连接真实 PLC，无协议报文。");
        m_last = result;
        return result;
    }

    result.message = QStringLiteral("通信桩：未连接 PLC，无协议。拟写入结果码 %1%2。")
                         .arg(verdictText(result.verdict),
                              decision.placeholder ? QStringLiteral("（演示占位）") : QString());
    if (decision.timedOut) {
        result.message += QStringLiteral(" 超时联锁：不写 OK。");
    }
    m_last = result;
    return result;
}

PlcPublishResult StubPlcGateway::last() const
{
    return m_last;
}

} // namespace bsv
