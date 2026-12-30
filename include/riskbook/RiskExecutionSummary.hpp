#pragma once

#include "riskbook/RiskExecutionResult.hpp"

#include <cstddef>
#include <stdexcept>

namespace riskbook {

enum class RiskOutcome {
    ParentRejected,
    ChildRejected,
    Completed,
    Incomplete
};

struct RiskExecutionSummary {
    ParentOrder parent;
    RiskOutcome outcome;
    std::size_t submittedChildren;
    Quantity executedQuantity;
    // Invalid requests have no meaningful remaining quantity or fill rate.
    std::optional<Quantity> remainingQuantity;
    std::optional<double> fillRate;
    std::optional<RiskDecision> rejection;
    std::optional<PortfolioSnapshot> terminal;
};

// Summarize a risk-aware executor result without replaying any trades.
// A denied child never reached the book. A submitted zero-fill child did.
[[nodiscard]] inline RiskExecutionSummary summarizeRiskExecution(
    const ParentOrder& parent, const RiskExecutionResult& result
) {
    const auto& denial = result.rejection;
    if (denial && (denial->approved() || denial->parentId() != parent.id)) {
        throw std::invalid_argument("Invalid risk rejection or parent ID");
    }
    if (!result.report) {
        if (!denial || denial->childAttempt() || result.terminal) {
            throw std::invalid_argument("Expected a parent rejection");
        }
        return {parent, RiskOutcome::ParentRejected, 0, 0,
                parent.isValid() ? std::optional{parent.quantity} : std::nullopt,
                parent.isValid() ? std::optional{0.0} : std::nullopt,
                denial, std::nullopt};
    }

    const auto& report = *result.report;
    if (!parent.isValid() || report.parent != parent || !result.terminal) {
        throw std::invalid_argument("Inconsistent risk execution report");
    }
    const auto count = report.executions.size();
    if (denial && denial->childAttempt() != count) {
        throw std::invalid_argument("Expected the next zero-based child attempt");
    }

    // Retry requests may overlap. Only actual fills consume parent quantity.
    Quantity remaining = parent.quantity;
    for (const auto& child : report.executions) {
        const auto filled = child.executedQuantity();
        if (filled < 0 || filled > child.requestedQuantity() || filled > remaining) {
            throw std::invalid_argument("Invalid executed quantity");
        }
        remaining -= filled;
    }
    if (denial && remaining == 0) {
        throw std::invalid_argument("Rejection after parent completion");
    }
    const auto filled = parent.quantity - remaining;
    const auto outcome = denial ? RiskOutcome::ChildRejected
        : remaining == 0 ? RiskOutcome::Completed : RiskOutcome::Incomplete;
    return {parent, outcome, count, filled, remaining,
            static_cast<double>(filled) / static_cast<double>(parent.quantity),
            denial, result.terminal};
}

} // namespace riskbook
