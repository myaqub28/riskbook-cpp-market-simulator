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

constexpr std::array<riskbook::Quantity, 9> orderSizes{
    100,
    250,
    500,
    1000,
    2500,
    5000,
    10000,
    25000,
    50000
};

constexpr std::uint64_t firstSeed = 1;
constexpr std::uint64_t lastSeed = 100;

constexpr std::size_t experimentsPerSize =
    lastSeed - firstSeed + 1;

constexpr std::size_t totalExperiments =
    orderSizes.size() * experimentsPerSize;

struct SensitivitySummary {
    riskbook::Quantity parentQuantity{};

    std::size_t experiments{};

    std::size_t immediateFullFills{};
    std::size_t twapFullFills{};

    std::size_t comparablePairs{};

    std::size_t twapWins{};
    std::size_t immediateWins{};
    std::size_t ties{};

    long double totalImmediateFillRate{};
    long double totalTwapFillRate{};

    long double totalDollarSavings{};
    long double totalBpsSavings{};
};

void recordResult(
    SensitivitySummary& summary,
    const riskbook::ExecutionComparison& result
) {
    constexpr long double tolerance = 1e-9L;

    const auto& immediate = result.immediate;
    const auto& twap = result.twap;

    if (immediate.requestedQuantity != summary.parentQuantity ||
        twap.requestedQuantity != summary.parentQuantity) {
        throw std::logic_error(
            "Experiment quantity does not match sensitivity group"
        );
    }

    ++summary.experiments;

    summary.totalImmediateFillRate += immediate.fillRate;
    summary.totalTwapFillRate += twap.fillRate;

    if (immediate.executedQuantity ==
        immediate.requestedQuantity) {
        ++summary.immediateFullFills;
    }

    if (twap.executedQuantity ==
        twap.requestedQuantity) {
        ++summary.twapFullFills;
    }

    const auto dollars = result.savingsDollars();
    const auto bps = result.savingsBps();

    if (!dollars || !bps) {
        return;
    }

    ++summary.comparablePairs;

    summary.totalDollarSavings += *dollars;
    summary.totalBpsSavings += *bps;

    if (*dollars > tolerance) {
        ++summary.twapWins;
    } else if (*dollars < -tolerance) {
        ++summary.immediateWins;
    } else {
        ++summary.ties;
    }
}

void writeOptional(
    std::ostream& output,
    const std::optional<long double>& value
) {
    if (value) {
        output << *value;
    }
}

void writeObservationHeader(std::ostream& output) {
    output
        << "parent_quantity,"
        << "seed,"
        << "immediate_executed_quantity,"
        << "twap_executed_quantity,"
        << "immediate_fill_rate,"
        << "twap_fill_rate,"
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
    const riskbook::ExecutionComparison& result
) {
    const auto& immediate = result.immediate;
    const auto& twap = result.twap;

    output
        << immediate.requestedQuantity << ','
        << result.seed << ','
        << immediate.executedQuantity << ','
        << twap.executedQuantity << ','
        << immediate.fillRate << ','
        << twap.fillRate << ',';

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

void writeSummaryHeader(std::ostream& output) {
    output
        << "parent_quantity,"
        << "experiments,"
        << "immediate_full_fills,"
        << "twap_full_fills,"
        << "mean_immediate_fill_rate,"
        << "mean_twap_fill_rate,"
        << "comparable_pairs,"
        << "twap_wins,"
        << "immediate_wins,"
        << "ties,"
        << "twap_win_rate,"
        << "mean_savings_dollars,"
        << "mean_savings_bps\n";
}

void writeSummary(
    std::ostream& output,
    const SensitivitySummary& summary
) {
    if (summary.experiments == 0) {
        throw std::logic_error(
            "Cannot summarize zero experiments"
        );
    }

    const long double count =
        static_cast<long double>(summary.experiments);

    output
        << summary.parentQuantity << ','
        << summary.experiments << ','
        << summary.immediateFullFills << ','
        << summary.twapFullFills << ','
        << summary.totalImmediateFillRate / count << ','
        << summary.totalTwapFillRate / count << ','
        << summary.comparablePairs << ','
        << summary.twapWins << ','
        << summary.immediateWins << ','
        << summary.ties << ',';

    if (summary.comparablePairs == 0) {
        output << ",,\n";
        return;
    }

    const long double comparable =
        static_cast<long double>(
            summary.comparablePairs
        );

    output
        << static_cast<long double>(
               summary.twapWins
           ) / comparable << ','
        << summary.totalDollarSavings / comparable << ','
        << summary.totalBpsSavings / comparable << '\n';
}

void runSensitivityAnalysis(
    std::ostream& observations,
    std::ostream& summaries
) {
    writeObservationHeader(observations);
    writeSummaryHeader(summaries);

    std::size_t completed{};

    for (const auto quantity : orderSizes) {
        riskbook::ExecutionExperimentConfig config{};

        config.parentQuantity = quantity;

        const riskbook::ExecutionExperiment experiment{
            config
        };

        SensitivitySummary summary{};

        summary.parentQuantity = quantity;

        for (std::size_t i = 0;
             i < experimentsPerSize;
             ++i) {
            const std::uint64_t seed =
                firstSeed + i;

            const auto result =
                experiment.run(seed);

            recordResult(summary, result);

            writeObservation(observations, result);

            ++completed;
        }

        writeSummary(summaries, summary);

        std::cout
            << "Quantity: " << quantity
            << " | Comparable: " << summary.comparablePairs
            << " | TWAP wins: " << summary.twapWins
            << " | Immediate wins: " << summary.immediateWins
            << " | Ties: " << summary.ties
            << " | Completed: " << completed
            << "/" << totalExperiments
            << '\n';
    }
}

} // namespace

int main() {
    try {
        const std::filesystem::path directory{
            "data/experiments"
        };

        std::filesystem::create_directories(directory);

        std::ofstream observations{
            directory / "order_size_observations.csv"
        };

        std::ofstream summaries{
            directory / "order_size_summary.csv"
        };

        if (!observations || !summaries) {
            throw std::runtime_error(
                "Unable to open sensitivity output files"
            );
        }

        const auto precision =
            std::numeric_limits<long double>::max_digits10;

        observations << std::setprecision(precision);
        summaries << std::setprecision(precision);

        std::cout
            << "RiskBook | Order Size Sensitivity Analysis\n";

        std::cout
            << "Order sizes: " << orderSizes.size()
            << '\n';

        std::cout
            << "Paired experiments: " << totalExperiments
            << '\n';

        std::cout
            << "Total simulations: " << totalExperiments * 2
            << "\n\n";

        runSensitivityAnalysis(
            observations,
            summaries
        );

        observations.close();
        summaries.close();

        if (!observations || !summaries) {
            throw std::runtime_error(
                "Failed to write sensitivity output files"
            );
        }

        std::cout
            << "\nOrder size sensitivity analysis completed.\n";

        return 0;
    } catch (const std::exception& error) {
        std::cerr
            << "Sensitivity analysis failed: "
            << error.what()
            << '\n';

        return 1;
    }
}