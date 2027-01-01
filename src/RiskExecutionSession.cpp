#include "riskbook/RiskExecutionSession.hpp"

#include <limits>
#include <stdexcept>
#include <utility>

namespace riskbook {

RiskExecutionSession::RiskExecutionSession(
    MarketSimulator& simulator, ParentOrder parent, SubmissionPolicy policy,
    const Portfolio& opening, PreTradeRiskManager manager,
    std::optional<Price> arrivalMark
) : simulator_(simulator), parent_(parent), policy_(policy), working_(opening),
    manager_(manager), admission_(manager_.evaluateParent(parent_, working_, arrivalMark)) {
    if (policy != SubmissionPolicy::FixedSchedule &&
        policy != SubmissionPolicy::RetryUnfilled) {
        throw std::invalid_argument("Invalid submission policy");
    }
    if (!admission_.approved()) {
        rejection_ = admission_;
    }
}

bool RiskExecutionSession::canSubmit() const noexcept {
    return !closed_ && !rejection_ && progress_.executedQuantity < parent_.quantity &&
           (policy_ == SubmissionPolicy::RetryUnfilled || scheduled_ < parent_.quantity);
}

RiskDecision RiskExecutionSession::submit(
    const ScheduledOrder& child, std::optional<Price> mark
) {
    if (!canSubmit()) {
        throw std::logic_error("Risk session cannot accept further submissions");
    }
    const SequenceNumber attempt = executions_.size();
    if (policy_ == SubmissionPolicy::FixedSchedule &&
        child.quantity > parent_.quantity - scheduled_) {
        rejection_ = RiskDecision::child(parent_.id, attempt,
            RiskRejection{RiskRejectionReason::InvalidRequest});
        return *rejection_;
    }

    // A simulation exception can follow a book mutation. Keep the session
    // closed on exception so a failed run cannot be retried or published.
    closed_ = true;
    auto result = simulator_.submitRiskCheckedChild(
        child, parent_, attempt, progress_, working_, manager_, mark);
    if (!result.decision.approved()) {
        rejection_ = result.decision;
        closed_ = false;
        return result.decision;
    }
    if (!result.execution) {
        throw std::logic_error("Approved child has no execution");
    }

    auto staged = working_;
    auto next = progress_;
    for (const auto& trade : result.execution->result.trades()) {
        staged.applyFill(trade.takerSide, trade.price, trade.quantity);
        // applyFill checked positive price, quantity and product.
        const auto value = trade.price * trade.quantity;
        if (value > std::numeric_limits<std::int64_t>::max() - next.executedNotionalCents ||
            trade.quantity > parent_.quantity - next.executedQuantity) {
            throw std::logic_error("Execution exceeds validated parent capacity");
        }
        next.executedNotionalCents += value;
        next.executedQuantity += trade.quantity;
    }
    executions_.push_back(std::move(*result.execution));
    working_ = staged;
    progress_ = next;
    if (policy_ == SubmissionPolicy::FixedSchedule) {
        scheduled_ += child.quantity;
    }
    closed_ = false;
    return result.decision;
}

std::vector<StrategyExecution> RiskExecutionSession::takeExecutions() {
    if (closed_ || !admission_.approved()) {
        throw std::logic_error("Risk session cannot release executions");
    }
    closed_ = true;
    return std::move(executions_);
}

} // namespace riskbook
