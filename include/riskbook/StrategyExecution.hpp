#pragma once

#include "riskbook/ExecutionResult.hpp"
#include "riskbook/ScheduledOrder.hpp"

namespace riskbook {

struct StrategyExecution {
    ScheduledOrder scheduledOrder;
    double submissionTime;
    ExecutionResult result;

    [[nodiscard]] Quantity requestedQuantity() const {
        return scheduledOrder.quantity;
    }

    [[nodiscard]] Quantity executedQuantity() const {
        return result.executedQuantity();
    }

    [[nodiscard]] Quantity unfilledQuantity() const {
        return result.canceledQuantity();
    }

    [[nodiscard]] bool fullyFilled() const {
        return result.fullyFilled();
    }

    [[nodiscard]] double fillRate() const {
        return static_cast<double>(executedQuantity()) /
               static_cast<double>(requestedQuantity());
    }
};

} // namespace riskbook