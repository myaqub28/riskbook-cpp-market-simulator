#pragma once

#include "riskbook/ExecutionReport.hpp"
#include "riskbook/PortfolioSnapshot.hpp"
#include "riskbook/RiskDecision.hpp"

#include <numeric>
#include <optional>

namespace riskbook {

// Parent rejection has no report or terminal snapshot. Child rejection
// retains the report through the original horizon, including earlier fills.
struct RiskExecutionResult {
    std::optional<ExecutionReport> report;
    std::optional<RiskDecision> rejection;
    std::optional<PortfolioSnapshot> terminal;
};

// Gross exposure uses integer cents. Round half cents up without adding
// signed prices. Portfolio valuation retains the exact fractional midpoint.
[[nodiscard]] inline std::optional<Price> exposureMarkCents(
    std::optional<Price> bid, std::optional<Price> ask
) {
    if (!bid || !ask || *bid <= 0 || *ask <= *bid) {
        return std::nullopt;
    }
    return std::midpoint(*ask, *bid);
}

} // namespace riskbook
