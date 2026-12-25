#include "riskbook/ExecutionMetrics.hpp"
#include "riskbook/MarketSimulator.hpp"
#include "riskbook/ParentOrder.hpp"
#include "riskbook/TwapExecutor.hpp"
#include "riskbook/TwapStrategy.hpp"

#include <cstddef>
#include <iomanip>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string_view>

namespace {

constexpr unsigned int seed = 42;

constexpr double warmupSeconds = 60.0;
constexpr double executionSeconds = 120.0;

constexpr riskbook::Quantity parentQuantity = 10000;

constexpr std::size_t immediateSlices = 1;
constexpr std::size_t twapSlices = 12;

riskbook::ExecutionReport runExperiment(
    std::size_t slices
) {
    riskbook::SimulationConfig config{};

    config.seed = seed;

    riskbook::MarketSimulator simulator{config};

    const riskbook::ParentOrder parent{
        1,
        riskbook::Side::Buy,
        parentQuantity
    };

    const riskbook::TwapStrategy strategy{
        executionSeconds,
        slices
    };

    const riskbook::TwapExecutor executor{
        strategy
    };

    return executor.execute(
        simulator,
        parent,
        warmupSeconds
    );
}

void printOptional(
    std::string_view label,
    const std::optional<long double>& value
) {
    std::cout << label;

    if (value.has_value()) {
        std::cout << *value;
    } else {
        std::cout << "N/A";
    }

    std::cout << '\n';
}

void printMetrics(
    std::string_view strategyName,
    const riskbook::ExecutionMetrics& metrics
) {
    std::cout << "\n=== " << strategyName << " ===\n";

    std::cout << "Requested shares: "
              << metrics.requestedQuantity << '\n';

    std::cout << "Executed shares: "
              << metrics.executedQuantity << '\n';

    std::cout << "Unfilled shares: "
              << metrics.unfilledQuantity << '\n';

    std::cout << "Child orders: "
              << metrics.childOrderCount << '\n';

    std::cout << "Trades: "
              << metrics.tradeCount << '\n';

    std::cout << "Fill rate (%): "
              << metrics.fillRate * 100.0 << '\n';

    printOptional(
        "Arrival midpoint ($): ",
        metrics.arrivalMidpoint
    );

    printOptional(
        "Average execution price ($): ",
        metrics.averageExecutionPrice
    );

    printOptional(
        "Execution cost ($): ",
        metrics.executionCostDollars
    );

    printOptional(
        "Execution cost (bps): ",
        metrics.executionCostBps
    );
}

} // namespace

int main() {
    std::cout << std::fixed << std::setprecision(6);

    std::cout << "RiskBook | Execution Strategy Comparison\n";

    std::cout << "Random seed: " << seed << '\n';

    std::cout << "Warm-up seconds: "
              << warmupSeconds << '\n';

    std::cout << "Execution seconds: "
              << executionSeconds << '\n';

    const auto immediateReport =
        runExperiment(immediateSlices);

    const auto twapReport =
        runExperiment(twapSlices);

    if (immediateReport.arrivalBid != twapReport.arrivalBid ||
        immediateReport.arrivalAsk != twapReport.arrivalAsk) {
        throw std::logic_error(
            "Strategies started with different arrival quotes"
        );
    }

    const auto immediateMetrics =
        riskbook::ExecutionMetrics::calculate(
            immediateReport
        );

    const auto twapMetrics =
        riskbook::ExecutionMetrics::calculate(
            twapReport
        );

    printMetrics(
        "Immediate execution",
        immediateMetrics
    );

    printMetrics(
        "TWAP execution",
        twapMetrics
    );

    return 0;
}