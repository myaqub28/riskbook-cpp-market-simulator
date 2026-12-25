#include "riskbook/ExecutionExperiment.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <optional>
#include <stdexcept>

namespace {

constexpr std::array<double, 5> arrivalRates{
    10.0,
    25.0,
    50.0,
    100.0,
    200.0
};

constexpr std::array<double, 5> executionDurations{
    15.0,
    30.0,
    60.0,
    120.0,
    240.0
};

constexpr riskbook::Quantity parentQuantity = 10000;

constexpr std::size_t twapSlices = 12;

constexpr double warmupSeconds = 60.0;

constexpr std::uint64_t firstSeed = 1;

constexpr std::size_t experimentsPerConfiguration = 100;

constexpr std::size_t configurationCount =
    arrivalRates.size() *
    executionDurations.size();

constexpr std::size_t totalExperiments =
    configurationCount *
    experimentsPerConfiguration;

constexpr std::size_t totalSimulations =
    totalExperiments * 2;

static_assert(configurationCount == 25);

static_assert(totalExperiments == 2500);

static_assert(totalSimulations == 5000);

void writeOptional(
    std::ostream& output,
    const std::optional<long double>& value
) {
    if (value.has_value()) {
        output << *value;
    }
}

void writeHeader(std::ostream& output) {
    output
        << "arrival_rate,"
        << "execution_duration,"
        << "seed,"
        << "parent_quantity,"
        << "twap_slices,"
        << "warmup_seconds,"
        << "immediate_executed_quantity,"
        << "twap_executed_quantity,"
        << "immediate_fill_rate,"
        << "twap_fill_rate,"
        << "immediate_trade_count,"
        << "twap_trade_count,"
        << "arrival_midpoint,"
        << "immediate_average_price,"
        << "twap_average_price,"
        << "immediate_cost_dollars,"
        << "twap_cost_dollars,"
        << "immediate_cost_bps,"
        << "twap_cost_bps,"
        << "savings_dollars,"
        << "savings_bps,"
        << "both_fully_filled\n";
}

void writeObservation(
    std::ostream& output,
    const riskbook::ExecutionExperimentConfig& config,
    const riskbook::ExecutionComparison& result
) {
    const auto& immediate = result.immediate;
    const auto& twap = result.twap;

    if (immediate.requestedQuantity != config.parentQuantity ||
        twap.requestedQuantity != config.parentQuantity) {
        throw std::logic_error(
            "Inconsistent parent order quantity"
        );
    }

    if (immediate.arrivalMidpoint != twap.arrivalMidpoint) {
        throw std::logic_error(
            "Inconsistent arrival midpoint"
        );
    }

    if (immediate.childOrderCount != 1 ||
        twap.childOrderCount != config.twapSlices) {
        throw std::logic_error(
            "Unexpected child order count"
        );
    }

    output
        << config.market.arrivalRate << ','
        << config.executionSeconds << ','
        << result.seed << ','
        << config.parentQuantity << ','
        << config.twapSlices << ','
        << config.warmupSeconds << ','
        << immediate.executedQuantity << ','
        << twap.executedQuantity << ','
        << immediate.fillRate << ','
        << twap.fillRate << ','
        << immediate.tradeCount << ','
        << twap.tradeCount << ',';

    writeOptional(output, immediate.arrivalMidpoint);
    output << ',';

    writeOptional(output, immediate.averageExecutionPrice);
    output << ',';

    writeOptional(output, twap.averageExecutionPrice);
    output << ',';

    writeOptional(output, immediate.executionCostDollars);
    output << ',';

    writeOptional(output, twap.executionCostDollars);
    output << ',';

    writeOptional(output, immediate.executionCostBps);
    output << ',';

    writeOptional(output, twap.executionCostBps);
    output << ',';

    writeOptional(output, result.savingsDollars());
    output << ',';

    writeOptional(output, result.savingsBps());
    output << ',';

    output << (result.bothFullyFilled() ? 1 : 0)
           << '\n';
}

void runConfiguration(
    std::ostream& output,
    double arrivalRate,
    double executionDuration
) {
    riskbook::ExecutionExperimentConfig config{};

    config.market.arrivalRate = arrivalRate;

    config.parentQuantity = parentQuantity;

    config.twapSlices = twapSlices;

    config.warmupSeconds = warmupSeconds;

    config.executionSeconds = executionDuration;

    config.side = riskbook::Side::Buy;

    const riskbook::ExecutionExperiment experiment{
        config
    };

    std::size_t immediateFullFills{};
    std::size_t twapFullFills{};

    std::size_t comparablePairs{};
    std::size_t twapWins{};
    std::size_t immediateWins{};
    std::size_t ties{};

    long double totalBpsSavings{};

    constexpr long double tolerance = 1e-9L;

    for (std::size_t i = 0;
         i < experimentsPerConfiguration;
         ++i) {
        const std::uint64_t seed = firstSeed + i;

        const auto result = experiment.run(seed);

        writeObservation(output, config, result);

        if (result.immediate.executedQuantity ==
            config.parentQuantity) {
            ++immediateFullFills;
        }

        if (result.twap.executedQuantity ==
            config.parentQuantity) {
            ++twapFullFills;
        }

        const auto dollars = result.savingsDollars();

        const auto bps = result.savingsBps();

        if (!dollars || !bps) {
            continue;
        }

        ++comparablePairs;

        totalBpsSavings += *bps;

        if (*dollars > tolerance) {
            ++twapWins;
        } else if (*dollars < -tolerance) {
            ++immediateWins;
        } else {
            ++ties;
        }
    }

    std::cout
        << "Rate: " << arrivalRate
        << " | Duration: " << executionDuration
        << " | Immediate fills: " << immediateFullFills
        << " | TWAP fills: " << twapFullFills
        << " | Comparable: " << comparablePairs
        << " | TWAP wins: " << twapWins
        << " | Immediate wins: " << immediateWins
        << " | Ties: " << ties
        << " | Mean savings (bps): ";

    if (comparablePairs > 0) {
        std::cout
            << totalBpsSavings /
               static_cast<long double>(comparablePairs);
    } else {
        std::cout << "N/A";
    }

    std::cout << '\n';
}

void runSensitivityAnalysis(
    std::ostream& output
) {
    writeHeader(output);

    std::size_t completedConfigurations{};

    for (const double arrivalRate : arrivalRates) {
        for (const double duration : executionDurations) {
            runConfiguration(
                output,
                arrivalRate,
                duration
            );

            ++completedConfigurations;

            if (!output) {
                throw std::runtime_error(
                    "Failed while writing experimental observations"
                );
            }
        }
    }

    if (completedConfigurations != configurationCount) {
        throw std::logic_error(
            "Unexpected number of completed configurations"
        );
    }
}

} // namespace

int main() {
    try {
        const std::filesystem::path directory{
            "data/experiments"
        };

        std::filesystem::create_directories(directory);

        const auto outputPath =
            directory / "market_activity_observations.csv";

        std::ofstream output{outputPath};

        if (!output) {
            throw std::runtime_error(
                "Unable to open market activity output file"
            );
        }

        output << std::setprecision(
            std::numeric_limits<long double>::max_digits10
        );

        std::cout
            << "RiskBook | Market Activity and Duration Sensitivity\n";

        std::cout
            << "Arrival rates: "
            << arrivalRates.size() << '\n';

        std::cout
            << "Execution durations: "
            << executionDurations.size() << '\n';

        std::cout
            << "Configurations: "
            << configurationCount << '\n';

        std::cout
            << "Paired experiments: "
            << totalExperiments << '\n';

        std::cout
            << "Total simulations: "
            << totalSimulations << "\n\n";

        runSensitivityAnalysis(output);

        output.close();

        if (!output) {
            throw std::runtime_error(
                "Failed to save market activity observations"
            );
        }

        std::cout
            << "\nAll configurations completed successfully.\n";

        std::cout
            << "Results saved to "
            << outputPath.string()
            << '\n';

        return 0;
    } catch (const std::exception& error) {
        std::cerr
            << "Market activity experiment failed: "
            << error.what()
            << '\n';

        return 1;
    }
}