#include "riskbook/PortfolioLedger.hpp"

#include "riskbook/ExecutionMetrics.hpp"

#include <cmath>
#include <stdexcept>
#include <type_traits>

namespace riskbook {

PortfolioSnapshot PortfolioLedger::applyReport(const ExecutionReport& report) {
    if (appliedParents_.contains(report.parent.id)) {
        throw std::invalid_argument("Parent report already applied");
    }
    if (!std::isfinite(report.startTime) || !std::isfinite(report.endTime) ||
        report.startTime < 0 || report.endTime <= report.startTime ||
        (previousEnd_ && report.startTime < *previousEnd_)) {
        throw std::invalid_argument("Invalid or overlapping report window");
    }
    if (report.submissionPolicy != SubmissionPolicy::FixedSchedule &&
        report.submissionPolicy != SubmissionPolicy::RetryUnfilled) {
        throw std::invalid_argument("Invalid submission policy");
    }

    // Reuse the simulator's parent, child, quote and retry validation.
    (void)ExecutionMetrics::calculate(report);
    auto staged = portfolio_;
    std::unordered_set<OrderId> children;
    double previousTime = report.startTime;
    for (const auto& execution : report.executions) {
        const auto& order = execution.result.order();
        if (!children.insert(order.id).second) {
            throw std::invalid_argument("Duplicate child order ID");
        }
        if (!std::isfinite(execution.submissionTime) ||
            execution.submissionTime < previousTime ||
            execution.submissionTime > report.endTime) {
            throw std::invalid_argument("Invalid child submission time");
        }
        previousTime = execution.submissionTime;
        // ExecutionResult validates trade identity, side and quantity.
        for (const auto& trade : execution.result.trades()) {
            staged.applyFill(trade.takerSide, trade.price, trade.quantity);
        }
    }
    const auto terminal = staged.snapshotFromQuotes(report.terminalBid, report.terminalAsk);

    // Insertion can allocate. After it succeeds, publishing must not throw.
    static_assert(std::is_nothrow_copy_assignable_v<Portfolio>);
    static_assert(std::is_nothrow_copy_constructible_v<PortfolioSnapshot>);
    appliedParents_.insert(report.parent.id);
    portfolio_ = staged;
    previousEnd_ = report.endTime;
    return terminal;
}

} // namespace riskbook
