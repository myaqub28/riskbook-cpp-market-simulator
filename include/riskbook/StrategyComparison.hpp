#pragma once

#include "riskbook/ExecutionComparison.hpp"
#include "riskbook/ExecutionMetrics.hpp"

#include <cstdint>

namespace riskbook {

struct StrategyComparison {
    std::uint64_t seed{};

    ExecutionMetrics immediate{};
    ExecutionMetrics twap{};
    ExecutionMetrics pov{};

    [[nodiscard]] bool allFullyFilled() const {
        return immediate.requestedQuantity > 0 &&
               immediate.requestedQuantity ==
                   twap.requestedQuantity &&
               immediate.requestedQuantity ==
                   pov.requestedQuantity &&
               immediate.executedQuantity ==
                   immediate.requestedQuantity &&
               twap.executedQuantity ==
                   twap.requestedQuantity &&
               pov.executedQuantity ==
                   pov.requestedQuantity;
    }

    [[nodiscard]] ExecutionComparison
    immediateVsTwap() const {
        return ExecutionComparison{
            seed,
            immediate,
            twap
        };
    }

    [[nodiscard]] ExecutionComparison
    immediateVsPov() const {
        return ExecutionComparison{
            seed,
            immediate,
            pov
        };
    }

    [[nodiscard]] ExecutionComparison
    twapVsPov() const {
        return ExecutionComparison{
            seed,
            twap,
            pov
        };
    }
};

} // namespace riskbook