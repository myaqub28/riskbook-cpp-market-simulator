#pragma once

#include "riskbook/ParentOrder.hpp"
#include "riskbook/Portfolio.hpp"
#include "riskbook/RiskDecision.hpp"
#include "riskbook/RiskLimits.hpp"
#include "riskbook/ScheduledOrder.hpp"

#include <optional>
#include <span>

namespace riskbook {

struct PreviewFill {
    Price priceCents{};
    Quantity quantity{};
};

// Actual fills for this parent only. Canceled attempts consume no budget.
struct ParentProgress {
    Quantity executedQuantity{};
    std::int64_t executedNotionalCents{};
};

class PreTradeRiskManager {
public:
    explicit PreTradeRiskManager(RiskLimits limits);

    // Exposure uses the full request at a positive integer-cent mark.
    // Cash and notional checks use the executable sweep at submission.
    [[nodiscard]] RiskDecision evaluateParent(
        const ParentOrder& parent, const Portfolio& opening,
        std::optional<Price> markCents = std::nullopt
    ) const;

    // Supply the complete executable sweep from the current book.
    // An engaged empty span means no liquidity. nullopt means unknown depth.
    [[nodiscard]] RiskDecision evaluateChild(
        const ParentOrder& parent,
        const ScheduledOrder& child,
        SequenceNumber attempt,
        ParentProgress progress,
        const Portfolio& current, // Includes all prior fills for this parent.
        std::optional<std::span<const PreviewFill>> preview = std::nullopt,
        std::optional<Price> markCents = std::nullopt
    ) const;

private:
    RiskLimits limits_;
};

} // namespace riskbook
