#include "riskbook/TwapExecutor.hpp"

#include "riskbook/RiskExecutionSession.hpp"

#include <utility>
#include <cmath>
#include <stdexcept>

namespace riskbook {

TwapExecutor::TwapExecutor(const TwapStrategy& strategy)
    : strategy_(strategy) {
}

ExecutionReport TwapExecutor::execute(
    MarketSimulator& simulator,
    const ParentOrder& parent,
    double warmupSeconds
) const {
    return run(simulator, parent, warmupSeconds, nullptr).report.value();
}

RiskExecutionResult TwapExecutor::executeWithRisk(
    MarketSimulator& simulator, const ParentOrder& parent,
    double warmupSeconds, const Portfolio& opening,
    const PreTradeRiskManager& manager
) const {
    const RiskInputs inputs{opening, manager};
    return run(simulator, parent, warmupSeconds, &inputs);
}

RiskExecutionResult TwapExecutor::run(
    MarketSimulator& simulator, const ParentOrder& parent,
    double warmupSeconds, const RiskInputs* risk
) const {
    if (!std::isfinite(warmupSeconds) ||
        warmupSeconds < 0.0) {
        throw std::invalid_argument(
            "Warm-up duration must be finite and non-negative"
        );
    }

    if (risk && !parent.isValid()) {
        return {std::nullopt, risk->manager.evaluateParent(parent, risk->opening),
                std::nullopt};
    }

    const auto schedule =
        strategy_.generateSchedule(parent);

    const double startTime =
        simulator.currentTime() + warmupSeconds;

    const double endTime =
        startTime + strategy_.durationSeconds();

    if (!std::isfinite(startTime) ||
        !std::isfinite(endTime) ||
        endTime <= startTime) {
        throw std::overflow_error(
            "Invalid execution time window"
        );
    }

    double previousTime = startTime;

    for (const auto& child : schedule) {
        const double targetTime =
            startTime + child.scheduledTime;

        if (!std::isfinite(targetTime) ||
            targetTime < startTime ||
            targetTime >= endTime ||
            (child.sliceIndex > 0 &&
             targetTime <= previousTime)) {
            throw std::overflow_error(
                "Invalid absolute submission time"
            );
        }

        previousTime = targetTime;
    }

    ExecutionReport report{};

    report.parent = parent;
    report.startTime = startTime;
    report.endTime = endTime;

    if (!risk) {
        report.executions.reserve(schedule.size());
    }

    simulator.advanceTo(startTime);

    report.arrivalBid =
        simulator.orderBook().bestBid();

    report.arrivalAsk =
        simulator.orderBook().bestAsk();

    std::optional<RiskExecutionSession> session;
    if (risk) {
        session.emplace(simulator, parent, SubmissionPolicy::FixedSchedule,
                        risk->opening, risk->manager,
                        exposureMarkCents(report.arrivalBid, report.arrivalAsk));
        if (!session->admission().approved()) {
            return {std::nullopt, session->admission(), std::nullopt};
        }
    }

    const Quantity initialExternalVolume =
        simulator.stats().tradedVolume;

    for (const auto& child : schedule) {
        const double targetTime =
            startTime + child.scheduledTime;

        simulator.advanceTo(targetTime);

        if (session) {
            const auto& book = simulator.orderBook();
            const auto mark = exposureMarkCents(book.bestBid(), book.bestAsk());
            if (!session->submit(child, mark).approved()) {
                break;
            }
        } else {
            report.executions.push_back(simulator.submitStrategyOrder(child));
        }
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