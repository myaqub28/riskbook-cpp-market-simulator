#include "riskbook/TwapExecutor.hpp"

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
    if (!std::isfinite(warmupSeconds) ||
        warmupSeconds < 0.0) {
        throw std::invalid_argument(
            "Warm-up duration must be finite and non-negative"
        );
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

    report.executions.reserve(schedule.size());

    simulator.advanceTo(startTime);

    report.arrivalBid =
        simulator.orderBook().bestBid();

    report.arrivalAsk =
        simulator.orderBook().bestAsk();

    const Quantity initialExternalVolume =
        simulator.stats().tradedVolume;

    for (const auto& child : schedule) {
        const double targetTime =
            startTime + child.scheduledTime;

        simulator.advanceTo(targetTime);

        report.executions.push_back(
            simulator.submitStrategyOrder(child)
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

    return report;
}

} // namespace riskbook