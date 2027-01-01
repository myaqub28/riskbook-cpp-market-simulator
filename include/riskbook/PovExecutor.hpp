#pragma once

#include "riskbook/ExecutionReport.hpp"
#include "riskbook/MarketSimulator.hpp"
#include "riskbook/PovStrategy.hpp"
#include "riskbook/RiskExecutionResult.hpp"

#include <cstddef>

namespace riskbook {

class PovExecutor {
public:
    PovExecutor(
        PovStrategy strategy,
        double durationSeconds,
        std::size_t observationCount
    );

    [[nodiscard]] double durationSeconds() const noexcept;

    [[nodiscard]] std::size_t observationCount() const noexcept;

    [[nodiscard]] double intervalSeconds() const noexcept;

    [[nodiscard]] ExecutionReport execute(
        MarketSimulator& simulator,
        const ParentOrder& parent,
        double warmupSeconds = 0.0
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
    PovStrategy strategy_;
    double durationSeconds_;
    std::size_t observationCount_;
};

} // namespace riskbook