#pragma once

#include "plc/IPlcGateway.h"

namespace bsv {

class StubPlcGateway final : public IPlcGateway {
public:
    PlcPublishResult publish(const Decision& decision) override;
    PlcPublishResult last() const;

private:
    PlcPublishResult m_last;
};

} // namespace bsv
