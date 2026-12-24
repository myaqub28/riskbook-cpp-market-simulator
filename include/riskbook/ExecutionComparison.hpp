#pragma once

#include "riskbook/ExecutionMetrics.hpp"

#include <cstdint>
#include <optional>

namespace riskbook {
struct ExecutionComparison {
    std::uint64_t seed{};

    ExecutionMetrics immediate{};
    ExecutionMetrics twap{};
    [[nodiscard]] bool bothFullyFilled() const {
        return immediate.requestedQuantity > 0 &&
               immediate.requestedQuantity ==
                   twap.requestedQuantity &&
               immediate.executedQuantity ==
                   immediate.requestedQuantity &&
               twap.executedQuantity ==
                   twap.requestedQuantity;
    }
    [[nodiscard]] std::optional<long double>
    savingsDollars() const {
        if (!bothFullyFilled() ||
            !immediate.executionCostDollars ||
            !twap.executionCostDollars) {
            return std::nullopt;
        }

        return *immediate.executionCostDollars -
               *twap.executionCostDollars;
    }
        [[nodiscard]] std::optional<long double>
    savingsBps() const {
        if (!bothFullyFilled() ||
            !immediate.executionCostBps ||
            !twap.executionCostBps) {
            return std::nullopt;
        }

        return *immediate.executionCostBps -
               *twap.executionCostBps;
    }
};

} // namespace riskbook