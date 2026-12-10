#pragma once

#include "core/Types.h"

namespace bsv {

// 设备通信。正式实现按现场 PLC 替换协议（EtherNet/IP、Modbus TCP 等）。
// 接口只传递结果码，不包含报文。
class IPlcGateway {
public:
    virtual ~IPlcGateway() = default;

    virtual PlcPublishResult publish(const Decision& decision) = 0;
};

} // namespace bsv
