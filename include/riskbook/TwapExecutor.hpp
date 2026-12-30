#pragma once

#include "riskbook/ExecutionReport.hpp"
#include "riskbook/MarketSimulator.hpp"
#include "riskbook/ParentOrder.hpp"
#include "riskbook/RiskExecutionResult.hpp"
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

    [[nodiscard]] RiskExecutionResult executeWithRisk(
        MarketSimulator& simulator, const ParentOrder& parent,
        double warmupSeconds, const Portfolio& opening,
        const PreTradeRiskManager& manager
    ) const;

private:
    struct RiskInputs {
        const Portfolio& opening;
        const PreTradeRiskManager& manager;
    };

    [[nodiscard]] RiskExecutionResult run(
        MarketSimulator& simulator, const ParentOrder& parent,
        double warmupSeconds, const RiskInputs* risk
    ) const;

    TwapStrategy strategy_;
};

} // namespace riskbook