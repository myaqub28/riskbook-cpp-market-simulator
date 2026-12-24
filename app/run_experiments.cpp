#include "riskbook/ExecutionExperiment.hpp"

#include <cmath>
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
#include <vector>

namespace {

constexpr std::uint64_t firstSeed = 1;
constexpr std::uint64_t lastSeed = 100;

constexpr std::size_t experimentCount =
    lastSeed - firstSeed + 1;

std::vector<riskbook::ExecutionComparison> runExperiments(
    const riskbook::ExecutionExperiment& experiment
) {
    std::vector<riskbook::ExecutionComparison> results;

    results.reserve(experimentCount);

    for (std::size_t i = 0; i < experimentCount; ++i) {
        const std::uint64_t seed = firstSeed + i;

        results.push_back(experiment.run(seed));

        if ((i + 1) % 10 == 0 ||
            i + 1 == experimentCount) {
            std::cout << "Completed "
                      << i + 1
                      << " / "
                      << experimentCount
                      << " paired experiments\n";
        }
    }

    return results;
}

void writeOptional(
    std::ostream& output,
    const std::optional<long double>& value
) {
    if (value.has_value()) {
        output << *value;
    }
}

void exportResults(
    const std::vector<riskbook::ExecutionComparison>& results,
    const std::filesystem::path& outputPath
) {
    if (outputPath.has_parent_path()) {
        std::filesystem::create_directories(
            outputPath.parent_path()
        );
    }

    std::ofstream output{outputPath};

    if (!output) {
        throw std::runtime_error(
            "Unable to open experiment results file"
        );
    }

    output << std::setprecision(
        std::numeric_limits<long double>::max_digits10
    );
    output
        << "seed,"
        << "requested_quantity,"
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
    for (const auto& result : results) {
        const auto& immediate = result.immediate;
        const auto& twap = result.twap;

        output
            << result.seed << ','
            << immediate.requestedQuantity << ','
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
    output.close();

    if (!output) {
        throw std::runtime_error(
            "Failed to write experiment results"
        );
    }
}

void printSummary(
    const std::vector<riskbook::ExecutionComparison>& results
) {
    std::size_t fullyFilled{};
    std::size_t comparable{};
    std::size_t twapWins{};
    std::size_t immediateWins{};
    std::size_t ties{};

    long double totalDollarSavings{};
    long double totalBpsSavings{};

    constexpr long double tolerance = 1e-9L;
for (const auto& result : results) {
        if (result.bothFullyFilled()) {
            ++fullyFilled;
        }

        const auto dollars = result.savingsDollars();
        const auto bps = result.savingsBps();

        if (!dollars || !bps) {
            continue;
        }

        ++comparable;

        totalDollarSavings += *dollars;
        totalBpsSavings += *bps;

        if (*dollars > tolerance) {
            ++twapWins;
        } else if (*dollars < -tolerance) {
            ++immediateWins;
        } else {
            ++ties;
        }
    }
    std::cout << "\n=== Experiment Summary ===\n";

    std::cout << "Total paired experiments: "
              << results.size() << '\n';

    std::cout << "Fully filled pairs: "
              << fullyFilled << '\n';

    std::cout << "Incomplete pairs: "
              << results.size() - fullyFilled << '\n';

    std::cout << "Comparable pairs: "
              << comparable << '\n';

    std::cout << "TWAP wins: "
              << twapWins << '\n';

    std::cout << "Immediate wins: "
              << immediateWins << '\n';

    std::cout << "Ties: "
              << ties << '\n';
    if (comparable == 0) {
        std::cout << "No comparable observations available.\n";
        return;
    }

    const long double count =
        static_cast<long double>(comparable);

    const long double meanDollarSavings =
        totalDollarSavings / count;

    const long double meanBpsSavings =
        totalBpsSavings / count;

    const long double twapWinRate =
        static_cast<long double>(twapWins) /
        count * 100.0L;
    std::cout << std::fixed << std::setprecision(6);

    std::cout << "Mean dollar savings: "
              << meanDollarSavings << '\n';

    std::cout << "Mean basis point savings: "
              << meanBpsSavings << '\n';

    std::cout << "TWAP win rate (%): "
              << twapWinRate << '\n';
}

} // namespace

int main() {
    try {
        const riskbook::ExecutionExperimentConfig config{};

        const riskbook::ExecutionExperiment experiment{
            config
        };

        std::cout << "RiskBook | Multi-Seed Execution Experiments\n";

        std::cout << "First seed: " << firstSeed << '\n';

        std::cout << "Last seed: " << lastSeed << '\n';

        std::cout << "Parent quantity: "
                  << config.parentQuantity << '\n';

        std::cout << "TWAP slices: "
                  << config.twapSlices << '\n';

        const auto results = runExperiments(experiment);

        const std::filesystem::path outputPath{
            "data/experiments/execution_comparison.csv"
        };

        exportResults(results, outputPath);

        printSummary(results);

        std::cout << "\nResults saved to "
                  << outputPath.string() << '\n';

        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Experiment failed: "
                  << error.what() << '\n';

        return 1;
    }
}