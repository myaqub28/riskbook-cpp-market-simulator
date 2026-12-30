#pragma once

#include "riskbook/ExecutionReport.hpp"
#include "riskbook/MarketSimulator.hpp"

#include <optional>
#include <vector>

namespace riskbook {

// One parent on one simulator. The caller advances the clock and owns the
// authoritative ledger. Only this session submits strategy orders during the run.
class RiskExecutionSession {
public:
    RiskExecutionSession(
        MarketSimulator& simulator, ParentOrder parent, SubmissionPolicy policy,
        const Portfolio& opening, PreTradeRiskManager manager,
        std::optional<Price> arrivalMark = std::nullopt
    );

    RiskExecutionSession(const RiskExecutionSession&) = delete;
    RiskExecutionSession& operator=(const RiskExecutionSession&) = delete;

    [[nodiscard]] const RiskDecision& admission() const noexcept { return admission_; }
    [[nodiscard]] const Portfolio& portfolio() const noexcept { return working_; }
    [[nodiscard]] ParentProgress progress() const noexcept { return progress_; }
    [[nodiscard]] const std::optional<RiskDecision>& rejection() const noexcept {
        return rejection_;
    }
    [[nodiscard]] bool canSubmit() const noexcept;
    [[nodiscard]] RiskDecision submit(
        const ScheduledOrder& child, std::optional<Price> mark = std::nullopt
    );

    // Close the session and transfer actual submissions to the caller's report.
    // A rejected parent has no report. A rejected child preserves prior fills.
    [[nodiscard]] std::vector<StrategyExecution> takeExecutions();

private:
    MarketSimulator& simulator_;
    ParentOrder parent_;
    SubmissionPolicy policy_;
    Portfolio working_;
    PreTradeRiskManager manager_;
    RiskDecision admission_;
    std::optional<RiskDecision> rejection_;
    ParentProgress progress_{};
    Quantity scheduled_{};
    std::vector<StrategyExecution> executions_;
    bool closed_{};
};

} // namespace riskbook
