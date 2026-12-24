#include "riskbook/ExecutionExperiment.hpp"

#include "riskbook/ExecutionMetrics.hpp"
#include "riskbook/MarketSimulator.hpp"
#include "riskbook/ParentOrder.hpp"
#include "riskbook/TwapExecutor.hpp"
#include "riskbook/TwapStrategy.hpp"

#include <cmath>
#include <stdexcept>
#include <utility>

namespace riskbook {
bool ExecutionExperimentConfig::isValid() const {
    return market.isValid() &&
           (side == Side::Buy || side == Side::Sell) &&
           parentQuantity > 0 &&
           std::isfinite(warmupSeconds) &&
           warmupSeconds >= 0.0 &&
           std::isfinite(executionSeconds) &&
           executionSeconds > 0.0 &&
           twapSlices > 0 &&
           std::cmp_less_equal(twapSlices, parentQuantity);
}

ExecutionExperiment::ExecutionExperiment(
    const ExecutionExperimentConfig& config
)
    : config_(config) {
    if (!config_.isValid()) {
        throw std::invalid_argument(
            "Invalid execution experiment configuration"
        );
    }
}

ExecutionComparison ExecutionExperiment::run(
    std::uint64_t seed
) const {
    auto marketConfig = config_.market;

    marketConfig.seed = seed;
    MarketSimulator immediateMarket{marketConfig};
    MarketSimulator twapMarket{marketConfig};

    const ParentOrder parent{
        1,
        config_.side,
        config_.parentQuantity
    };

    const TwapStrategy immediateStrategy{
        config_.executionSeconds,
        1
    };

    const TwapStrategy twapStrategy{
        config_.executionSeconds,
        config_.twapSlices
    };

    const TwapExecutor immediateExecutor{
        immediateStrategy
    };

    const TwapExecutor twapExecutor{
        twapStrategy
    };

    const auto immediateReport =
        immediateExecutor.execute(
            immediateMarket,
            parent,
            config_.warmupSeconds
        );

    const auto twapReport =
        twapExecutor.execute(
            twapMarket,
            parent,
            config_.warmupSeconds
        );
    
    if (immediateReport.arrivalBid !=
            twapReport.arrivalBid ||
        immediateReport.arrivalAsk !=
            twapReport.arrivalAsk) {
        throw std::logic_error(
            "Execution experiments have different arrival quotes"
        );
    }

    ExecutionComparison comparison{};

    comparison.seed = seed;

    comparison.immediate =
        ExecutionMetrics::calculate(immediateReport);

    comparison.twap =
        ExecutionMetrics::calculate(twapReport);

    return comparison;
}

} // namespace riskbook