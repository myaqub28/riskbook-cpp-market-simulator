#pragma once

#include "riskbook/ExecutionReport.hpp"
#include "riskbook/Portfolio.hpp"

#include <optional>
#include <unordered_set>

namespace riskbook {

// One account per strategy run. Deliver complete, non-overlapping reports
// chronologically, with a unique parent ID for each report in this ledger.
class PortfolioLedger {
public:
    explicit PortfolioLedger(std::int64_t initialCashCents)
        : portfolio_(initialCashCents) {}

    [[nodiscard]] const Portfolio& portfolio() const noexcept {
        return portfolio_;
    }

    // Commit all owned fills together and return the terminal valuation.
    // The caller is responsible for routing reports to the correct account.
    [[nodiscard]] PortfolioSnapshot applyReport(const ExecutionReport& report);

private:
    Portfolio portfolio_;
    std::unordered_set<OrderId> appliedParents_;
    std::optional<double> previousEnd_;
};

} // namespace riskbook
