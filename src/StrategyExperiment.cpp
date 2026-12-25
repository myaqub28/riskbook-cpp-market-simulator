#include "riskbook/StrategyExperiment.hpp"

#include "riskbook/ExecutionMetrics.hpp"
#include "riskbook/ExecutionReport.hpp"
#include "riskbook/MarketSimulator.hpp"
#include "riskbook/ParentOrder.hpp"
#include "riskbook/PovExecutor.hpp"
#include "riskbook/PovStrategy.hpp"
#include "riskbook/TwapExecutor.hpp"
#include "riskbook/TwapStrategy.hpp"

#include <cmath>
#include <stdexcept>

namespace riskbook {
namespace {

void validateArrivalQuotes(
    const ExecutionReport& first,
    const ExecutionReport& second
) {
    if (first.arrivalBid != second.arrivalBid ||
        first.arrivalAsk != second.arrivalAsk) {
        throw std::logic_error(
            "Strategies started with different arrival quotes"
        );
    }
}

} // namespace

bool StrategyExperimentConfig::isValid() const {
    const double endTime =
        execution.warmupSeconds +
        execution.executionSeconds;

    return execution.isValid() &&
           participationBps >= 1 &&
           participationBps <= 10000 &&
           povObservations > 0 &&
           std::isfinite(endTime) &&
           endTime > execution.warmupSeconds;
}

StrategyExperiment::StrategyExperiment(
    const StrategyExperimentConfig& config
)
    : config_(config) {
    if (!config_.isValid()) {
        throw std::invalid_argument(
            "Invalid strategy experiment configuration"
        );
    }
}

StrategyComparison StrategyExperiment::run(
    std::uint64_t seed
) const {
    const auto& execution = config_.execution;

    auto marketConfig = execution.market;
    marketConfig.seed = seed;

    MarketSimulator immediateMarket{marketConfig};
    MarketSimulator twapMarket{marketConfig};
    MarketSimulator povMarket{marketConfig};

    const ParentOrder parent{
        1,
        execution.side,
        execution.parentQuantity
    };

    const TwapExecutor immediateExecutor{
        TwapStrategy{
            execution.executionSeconds,
            1
        }
    };

    const TwapExecutor twapExecutor{
        TwapStrategy{
            execution.executionSeconds,
            execution.twapSlices
        }
    };

    const PovExecutor povExecutor{
        PovStrategy{
            config_.participationBps
        },
        execution.executionSeconds,
        config_.povObservations
    };

    const auto immediateReport =
        immediateExecutor.execute(
            immediateMarket,
            parent,
            execution.warmupSeconds
        );

    const auto twapReport =
        twapExecutor.execute(
            twapMarket,
            parent,
            execution.warmupSeconds
        );

    const auto povReport =
        povExecutor.execute(
            povMarket,
            parent,
            execution.warmupSeconds
        );

    validateArrivalQuotes(
        immediateReport,
        twapReport
    );

    validateArrivalQuotes(
        immediateReport,
        povReport
    );

    StrategyComparison comparison{};

    comparison.seed = seed;

    comparison.immediate =
        ExecutionMetrics::calculate(immediateReport);

    comparison.twap =
        ExecutionMetrics::calculate(twapReport);

    comparison.pov =
        ExecutionMetrics::calculate(povReport);

    return comparison;
}

} // namespace riskbook