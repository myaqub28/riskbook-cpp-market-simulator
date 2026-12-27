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
#include <utility>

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

StrategyReports StrategyExperiment::runReports(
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

    auto immediateReport =
        immediateExecutor.execute(
            immediateMarket,
            parent,
            execution.warmupSeconds
        );

    auto twapReport =
        twapExecutor.execute(
            twapMarket,
            parent,
            execution.warmupSeconds
        );

    auto povReport =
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

    return {std::move(immediateReport), std::move(twapReport), std::move(povReport)};
}

StrategyComparison StrategyExperiment::run(std::uint64_t seed) const {
    const auto reports = runReports(seed);
    StrategyComparison comparison{};

    comparison.seed = seed;

    comparison.immediate =
        ExecutionMetrics::calculate(reports.immediate);

    comparison.twap =
        ExecutionMetrics::calculate(reports.twap);

    comparison.pov =
        ExecutionMetrics::calculate(reports.pov);

    return comparison;
}

} // namespace riskbook