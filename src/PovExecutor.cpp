#include "riskbook/PovExecutor.hpp"

#include "riskbook/RiskExecutionSession.hpp"

#include <cmath>
#include <stdexcept>
#include <utility>

namespace riskbook {
PovExecutor::PovExecutor(
    PovStrategy strategy,
    double durationSeconds,
    std::size_t observationCount
)
    : strategy_(std::move(strategy)),
      durationSeconds_(durationSeconds),
      observationCount_(observationCount) {
    if (!std::isfinite(durationSeconds_) ||
        durationSeconds_ <= 0.0) {
        throw std::invalid_argument(
            "POV duration must be finite and positive"
        );
    }

    if (observationCount_ == 0) {
        throw std::invalid_argument(
            "POV observation count must be positive"
        );
    }

    if (intervalSeconds() <= 0.0) {
        throw std::invalid_argument(
            "POV observation interval is too small to represent"
        );
    }
}

double PovExecutor::durationSeconds() const noexcept {
    return durationSeconds_;
}

std::size_t PovExecutor::observationCount() const noexcept {
    return observationCount_;
}

double PovExecutor::intervalSeconds() const noexcept {
    return durationSeconds_ /
           static_cast<double>(observationCount_);
}

ExecutionReport PovExecutor::execute(
    MarketSimulator& simulator,
    const ParentOrder& parent,
    double warmupSeconds
) const {
    return run(simulator, parent, warmupSeconds, nullptr).report.value();
}

RiskExecutionResult PovExecutor::executeWithRisk(
    MarketSimulator& simulator, const ParentOrder& parent,
    double warmupSeconds, const Portfolio& opening,
    const PreTradeRiskManager& manager
) const {
    const RiskInputs inputs{opening, manager};
    return run(simulator, parent, warmupSeconds, &inputs);
}

RiskExecutionResult PovExecutor::run(
    MarketSimulator& simulator, const ParentOrder& parent,
    double warmupSeconds, const RiskInputs* risk
) const {
    if (!parent.isValid()) {
        if (risk) {
            return {std::nullopt, risk->manager.evaluateParent(parent, risk->opening),
                    std::nullopt};
        }
        throw std::invalid_argument(
            "Invalid POV parent order"
        );
    }

    if (!std::isfinite(warmupSeconds) ||
        warmupSeconds < 0.0) {
        throw std::invalid_argument(
            "POV warm-up must be finite and non-negative"
        );
    }

    const double startTime =
        simulator.currentTime() + warmupSeconds;

    const double endTime =
        startTime + durationSeconds_;

    if (!std::isfinite(startTime) ||
        !std::isfinite(endTime) ||
        endTime <= startTime) {
        throw std::overflow_error(
            "Invalid POV execution time window"
        );
    }

    const double interval = intervalSeconds();

    ExecutionReport report{};

    report.parent = parent;
    report.startTime = startTime;
    report.endTime = endTime;

    report.submissionPolicy =
        SubmissionPolicy::RetryUnfilled;

    simulator.advanceTo(startTime);

    report.arrivalBid =
        simulator.orderBook().bestBid();

    report.arrivalAsk =
        simulator.orderBook().bestAsk();

    std::optional<RiskExecutionSession> session;
    if (risk) {
        session.emplace(simulator, parent, report.submissionPolicy,
                        risk->opening, risk->manager,
                        exposureMarkCents(report.arrivalBid, report.arrivalAsk));
        if (!session->admission().approved()) {
            return {std::nullopt, session->admission(), std::nullopt};
        }
    }

    const Quantity initialExternalVolume =
        simulator.stats().tradedVolume;

    Quantity executedQuantity{};

    double previousTime = startTime;

    for (std::size_t i = 0; i < observationCount_; ++i) {
        if (executedQuantity == parent.quantity) {
            break;
        }

        const bool finalObservation =
            i == observationCount_ - 1;

        const double targetTime =
            finalObservation
                ? endTime
                : startTime +
                    static_cast<double>(i + 1) * interval;

        if (!std::isfinite(targetTime) ||
            targetTime <= previousTime ||
            targetTime > endTime ||
            (!finalObservation && targetTime >= endTime)) {
            throw std::overflow_error(
                "Invalid POV observation timestamp"
            );
        }

        simulator.advanceTo(targetTime);

        previousTime = targetTime;

        const Quantity currentExternalVolume =
            simulator.stats().tradedVolume;

        if (currentExternalVolume < initialExternalVolume) {
            throw std::logic_error(
                "External trading volume decreased"
            );
        }

        const Quantity externalVolume =
            currentExternalVolume - initialExternalVolume;

        const Quantity childQuantity =
            strategy_.nextChildQuantity(
                parent.quantity,
                executedQuantity,
                externalVolume
            );

        if (childQuantity == 0) {
            continue;
        }

        const ScheduledOrder child{
            parent.id,
            i,
            parent.side,
            childQuantity,
            targetTime - startTime
        };

        if (session) {
            const auto& book = simulator.orderBook();
            const auto mark = exposureMarkCents(book.bestBid(), book.bestAsk());
            if (!session->submit(child, mark).approved()) {
                break;
            }
            // Canceled shares remain eligible at later observations.
            executedQuantity = session->progress().executedQuantity;
            continue;
        }

        auto execution =
            simulator.submitStrategyOrder(child);

        const Quantity filled =
            execution.executedQuantity();

        if (filled < 0 || filled > childQuantity) {
            throw std::logic_error(
                "Invalid POV child execution quantity"
            );
        }

        executedQuantity += filled;

        report.executions.push_back(
            std::move(execution)
        );
    }

    simulator.advanceTo(endTime);

    report.terminalBid =
        simulator.orderBook().bestBid();

    report.terminalAsk =
        simulator.orderBook().bestAsk();

    const Quantity finalExternalVolume =
        simulator.stats().tradedVolume;

    if (finalExternalVolume < initialExternalVolume) {
        throw std::logic_error(
            "External traded volume decreased during execution"
        );
    }

    report.externalTradedVolume =
        finalExternalVolume - initialExternalVolume;

    if (!session) {
        return {std::move(report), std::nullopt, std::nullopt};
    }
    report.executions = session->takeExecutions();
    const auto terminal = session->portfolio().snapshotFromQuotes(
        report.terminalBid, report.terminalAsk);
    return {std::move(report), session->rejection(), terminal};
}

} // namespace riskbook