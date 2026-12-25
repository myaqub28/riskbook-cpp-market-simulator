#include "riskbook/ExecutionMetrics.hpp"

#include <limits>
#include <stdexcept>

namespace riskbook {

ExecutionMetrics ExecutionMetrics::calculate(
    const ExecutionReport& report
) {
    if (!report.parent.isValid()) {
        throw std::invalid_argument(
            "Invalid parent order in execution report"
        );
    }

    ExecutionMetrics metrics{};

    metrics.requestedQuantity = report.parent.quantity;

    metrics.childOrderCount = report.executions.size();

    Quantity scheduledQuantity{};

    long double tradedNotionalCents{};

        for (const auto& execution : report.executions) {
        const auto& child = execution.scheduledOrder;
        const auto& order = execution.result.order();

        if (!child.isValid() ||
            child.parentId != report.parent.id ||
            child.side != report.parent.side ||
            order.side != child.side ||
            order.quantity != child.quantity ||
            order.limitPrice.has_value()) {
            throw std::invalid_argument(
                "Inconsistent strategy execution record"
            );
        }

        const Quantity remaining =
            metrics.requestedQuantity -
            metrics.executedQuantity;

        if (child.quantity > remaining) {
            throw std::invalid_argument(
                "Child quantity exceeds remaining parent quantity"
            );
        }

        if (report.submissionPolicy ==
            SubmissionPolicy::FixedSchedule) {
            if (child.quantity >
                metrics.requestedQuantity - scheduledQuantity) {
                throw std::invalid_argument(
                    "Scheduled quantity exceeds parent quantity"
                );
            }

            scheduledQuantity += child.quantity;
        }

        const Quantity executed =
            execution.executedQuantity();

        if (executed < 0 ||
            executed > child.quantity) {
            throw std::invalid_argument(
                "Invalid executed quantity"
            );
        }

        metrics.executedQuantity += executed;

        if (execution.result.trades().size() >
            std::numeric_limits<std::size_t>::max() -
            metrics.tradeCount) {
            throw std::overflow_error(
                "Trade count overflow"
            );
        }

        metrics.tradeCount +=
            execution.result.trades().size();

        for (const auto& trade : execution.result.trades()) {
            tradedNotionalCents +=
                static_cast<long double>(trade.price) *
                static_cast<long double>(trade.quantity);
        }
    }

    metrics.unfilledQuantity =
        metrics.requestedQuantity -
        metrics.executedQuantity;

    metrics.fillRate =
        static_cast<double>(metrics.executedQuantity) /
        static_cast<double>(metrics.requestedQuantity);
    if (report.externalTradedVolume.has_value()) {
        const Quantity externalVolume =
            *report.externalTradedVolume;

        if (externalVolume < 0) {
            throw std::invalid_argument(
                "External traded volume cannot be negative"
            );
        }

        metrics.externalTradedVolume = externalVolume;

        if (externalVolume > 0) {
            metrics.realizedParticipationRate =
                static_cast<long double>(
                    metrics.executedQuantity
                ) /
                static_cast<long double>(
                    externalVolume
                );
        }
    }

    if (metrics.executedQuantity > 0) {
        metrics.averageExecutionPrice =
            tradedNotionalCents /
            static_cast<long double>(
                metrics.executedQuantity
            ) /
            100.0L;
    }

    if ((report.arrivalBid && *report.arrivalBid <= 0) ||
        (report.arrivalAsk && *report.arrivalAsk <= 0)) {
        throw std::invalid_argument(
            "Invalid arrival price"
        );
    }

    if (report.arrivalBid && report.arrivalAsk) {
        if (*report.arrivalBid >= *report.arrivalAsk) {
            throw std::invalid_argument(
                "Invalid arrival spread"
            );
        }

        metrics.arrivalMidpoint =
            (
                static_cast<long double>(*report.arrivalBid) +
                static_cast<long double>(*report.arrivalAsk)
            ) / 200.0L;
    }

    if (metrics.averageExecutionPrice &&
        metrics.arrivalMidpoint) {
        const long double direction =
            report.parent.side == Side::Buy
                ? 1.0L
                : -1.0L;

        const long double priceDifference =
            direction *
            (
                *metrics.averageExecutionPrice -
                *metrics.arrivalMidpoint
            );

        metrics.executionCostDollars =
            priceDifference *
            static_cast<long double>(
                metrics.executedQuantity
            );

        metrics.executionCostBps =
            priceDifference /
            *metrics.arrivalMidpoint *
            10000.0L;
    }

    return metrics;
}

} // namespace riskbook