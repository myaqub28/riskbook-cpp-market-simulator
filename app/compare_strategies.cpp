#include "riskbook/ExecutionMetrics.hpp"
#include "riskbook/ExecutionReport.hpp"
#include "riskbook/MarketSimulator.hpp"
#include "riskbook/ParentOrder.hpp"
#include "riskbook/PovExecutor.hpp"
#include "riskbook/PovStrategy.hpp"
#include "riskbook/SimulationConfig.hpp"
#include "riskbook/TwapExecutor.hpp"
#include "riskbook/TwapStrategy.hpp"

#include <cstddef>
#include <cstdint>
#include <exception>
#include <iomanip>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string_view>

namespace {

constexpr std::uint64_t seed = 42;

constexpr double warmupSeconds = 60.0;
constexpr double executionSeconds = 120.0;

constexpr riskbook::Quantity parentQuantity = 10000;

constexpr std::size_t immediateSlices = 1;
constexpr std::size_t twapSlices = 12;
constexpr std::size_t povObservations = 12;

constexpr std::int32_t participationBps = 1000;

template <typename Executor>
riskbook::ExecutionReport runExperiment(
    const Executor& executor
) {
    riskbook::SimulationConfig config{};
    config.seed = seed;

    riskbook::MarketSimulator simulator{config};

    const riskbook::ParentOrder parent{
        1,
        riskbook::Side::Buy,
        parentQuantity
    };

    return executor.execute(
        simulator,
        parent,
        warmupSeconds
    );
}

void validateArrivalQuotes(
    const riskbook::ExecutionReport& first,
    const riskbook::ExecutionReport& second
) {
    if (first.arrivalBid != second.arrivalBid ||
        first.arrivalAsk != second.arrivalAsk) {
        throw std::logic_error(
            "Strategies started with different arrival quotes"
        );
    }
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

    std::cout << "Fully executed: "
              << (metrics.unfilledQuantity == 0)
              << '\n';
    std::cout << "External traded volume: ";

    if (metrics.externalTradedVolume.has_value()) {
        std::cout << *metrics.externalTradedVolume;
    } else {
        std::cout << "N/A";
    }

    std::cout << '\n';

    std::cout << "Realized external participation (%): ";

    if (metrics.realizedParticipationRate.has_value()) {
        std::cout
            << *metrics.realizedParticipationRate * 100.0L;
    } else {
        std::cout << "N/A";
    }

    std::cout << '\n';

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

bool isComparable(
    const riskbook::ExecutionMetrics& first,
    const riskbook::ExecutionMetrics& second
) {
    return first.requestedQuantity ==
               second.requestedQuantity &&
           first.unfilledQuantity == 0 &&
           second.unfilledQuantity == 0 &&
           first.executionCostDollars.has_value() &&
           second.executionCostDollars.has_value() &&
           first.executionCostBps.has_value() &&
           second.executionCostBps.has_value();
}

void printComparison(
    std::string_view baselineName,
    const riskbook::ExecutionMetrics& baseline,
    std::string_view alternativeName,
    const riskbook::ExecutionMetrics& alternative
) {
    std::cout << "\n=== "
              << baselineName
              << " vs "
              << alternativeName
              << " ===\n";

    if (!isComparable(baseline, alternative)) {
        std::cout << "Comparable: false\n";
        std::cout << "Savings ($): N/A\n";
        std::cout << "Savings (bps): N/A\n";
        return;
    }

    const long double savingsDollars =
        *baseline.executionCostDollars -
        *alternative.executionCostDollars;

    const long double savingsBps =
        *baseline.executionCostBps -
        *alternative.executionCostBps;

    std::cout << "Comparable: true\n";

    std::cout << "Savings ($): "
              << savingsDollars << '\n';

    std::cout << "Savings (bps): "
              << savingsBps << '\n';
}

} // namespace

int main() {
    try {
        std::cout << std::fixed
                  << std::setprecision(6)
                  << std::boolalpha;

        std::cout
            << "RiskBook | Three-Strategy Execution Comparison\n";

        std::cout << "Random seed: "
                  << seed << '\n';

        std::cout << "Parent quantity: "
                  << parentQuantity << '\n';

        std::cout << "Warm-up seconds: "
                  << warmupSeconds << '\n';

        std::cout << "Execution seconds: "
                  << executionSeconds << '\n';

        std::cout << "TWAP slices: "
                  << twapSlices << '\n';

        std::cout << "POV observations: "
                  << povObservations << '\n';

        std::cout << "POV participation target (%): "
                  << participationBps / 100.0 << '\n';

        const riskbook::TwapExecutor immediateExecutor{
            riskbook::TwapStrategy{
                executionSeconds,
                immediateSlices
            }
        };

        const riskbook::TwapExecutor twapExecutor{
            riskbook::TwapStrategy{
                executionSeconds,
                twapSlices
            }
        };

        const riskbook::PovExecutor povExecutor{
            riskbook::PovStrategy{participationBps},
            executionSeconds,
            povObservations
        };

        const auto immediateReport =
            runExperiment(immediateExecutor);

        const auto twapReport =
            runExperiment(twapExecutor);

        const auto povReport =
            runExperiment(povExecutor);

        validateArrivalQuotes(
            immediateReport,
            twapReport
        );

        validateArrivalQuotes(
            immediateReport,
            povReport
        );

        const auto immediateMetrics =
            riskbook::ExecutionMetrics::calculate(
                immediateReport
            );

        const auto twapMetrics =
            riskbook::ExecutionMetrics::calculate(
                twapReport
            );

        const auto povMetrics =
            riskbook::ExecutionMetrics::calculate(
                povReport
            );

        printMetrics("Immediate", immediateMetrics);
        printMetrics("TWAP", twapMetrics);
        printMetrics("POV", povMetrics);

        printComparison(
            "Immediate",
            immediateMetrics,
            "TWAP",
            twapMetrics
        );

        printComparison(
            "Immediate",
            immediateMetrics,
            "POV",
            povMetrics
        );

        printComparison(
            "TWAP",
            twapMetrics,
            "POV",
            povMetrics
        );

        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Execution comparison failed: "
                  << error.what() << '\n';

        return 1;
    }
}