#pragma once

#include "riskbook/ExecutionReport.hpp"
#include "riskbook/MarketSimulator.hpp"
#include "riskbook/ParentOrder.hpp"
#include "riskbook/TwapStrategy.hpp"

namespace riskbook {

class TwapExecutor {
public:
    explicit TwapExecutor(const TwapStrategy& strategy);

    [[nodiscard]] ExecutionReport execute(
        MarketSimulator& simulator,
        const ParentOrder& parent,
        double warmupSeconds
    ) const;

private:
    TwapStrategy strategy_;
};

} // namespace riskbook