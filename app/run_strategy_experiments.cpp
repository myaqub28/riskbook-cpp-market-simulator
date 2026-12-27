#include "riskbook/ExecutionMetrics.hpp"
#include "riskbook/StrategyComparison.hpp"
#include "riskbook/StrategyExperiment.hpp"

#include <array>
#include <cstdint>
#include <exception>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <locale>
#include <optional>
#include <ostream>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace {

constexpr std::uint64_t firstSeed = 1;
constexpr std::uint64_t lastSeed = 100;
riskbook::StrategyExperimentConfig baselineConfig() {
    riskbook::StrategyExperimentConfig config{};

    config.execution.side = riskbook::Side::Buy;
    config.execution.parentQuantity = 10000;
    config.execution.warmupSeconds = 60.0;
    config.execution.executionSeconds = 120.0;
    config.execution.market.arrivalRate = 100.0;
    config.execution.twapSlices = 12;

    config.participationBps = 1000;
    config.povObservations = 12;

    return config;
}

std::vector<riskbook::StrategyExperimentConfig>
buildConfigurations(std::string_view mode) {
    if (mode == "baseline") {
        return {baselineConfig()};
    }

    if (mode == "participation") {
        constexpr std::int32_t participationRates[] = {
            100,
            250,
            500,
            600,
            650,
            750,
            1000,
            1500,
            2500
        };

        std::vector<riskbook::StrategyExperimentConfig>
            configurations;

        for (const auto rate : participationRates) {
            auto config = baselineConfig();

            config.participationBps = rate;

            configurations.push_back(config);
        }

        return configurations;
    }

    if (mode == "boundary") {
        std::vector<riskbook::StrategyExperimentConfig>
            configurations;

        configurations.reserve(16);

        for (std::int32_t rate = 600;
             rate <= 750;
             rate += 10) {
            auto config = baselineConfig();

            config.participationBps = rate;

            configurations.push_back(config);
        }

        return configurations;
    }

    if (mode == "order-size") {
        constexpr riskbook::Quantity parentQuantities[] = {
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

        std::vector<riskbook::StrategyExperimentConfig>
            configurations;

        configurations.reserve(9);

        for (const auto quantity : parentQuantities) {
            auto config = baselineConfig();

            config.execution.parentQuantity = quantity;

            configurations.push_back(config);
        }

        return configurations;
    }

    if (mode == "market-activity") {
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

        std::vector<riskbook::StrategyExperimentConfig>
            configurations;

        configurations.reserve(
            arrivalRates.size() * executionDurations.size()
        );

        for (const double arrivalRate : arrivalRates) {
            for (
                const double executionDuration :
                executionDurations
            ) {
                auto config = baselineConfig();

                config.execution.market.arrivalRate =
                    arrivalRate;

                config.execution.executionSeconds =
                    executionDuration;

                configurations.push_back(config);
            }
        }

        return configurations;
    }

    throw std::invalid_argument(
        "Unknown experiment mode"
    );
}

template <typename T>
void writeOptional(
    std::ostream& output,
    const std::optional<T>& value
) {
    if (value.has_value()) {
        output << *value;
    }
}

void writeHeader(
    std::ostream& output,
    bool includeShortfall
) {
    output
        << "seed,"
        << "strategy,"
        << "side,"
        << "parent_quantity,"
        << "warmup_seconds,"
        << "execution_seconds,"
        << "arrival_rate,"
        << "twap_slices,"
        << "pov_observations,"
        << "participation_bps,"
        << "executed_quantity,"
        << "unfilled_quantity,"
        << "child_order_count,"
        << "trade_count,"
        << "fill_rate,"
        << "fully_executed,"
        << "arrival_midpoint,"
        << "average_execution_price,"
        << "execution_cost_dollars,"
        << "execution_cost_bps,"
        << "external_traded_volume,"
        << "realized_participation_rate";

    if (includeShortfall) {
        output
            << ",terminal_midpoint"
            << ",opportunity_cost_dollars"
            << ",opportunity_cost_bps"
            << ",implementation_shortfall_dollars"
            << ",implementation_shortfall_bps";
    }

    output << '\n';
}

void writeStrategy(
    std::ostream& output,
    std::uint64_t seed,
    std::string_view strategy,
    const riskbook::ExecutionMetrics& metrics,
    const riskbook::StrategyExperimentConfig& config,
    bool includeShortfall
) {
    const auto& execution = config.execution;

    const auto side =
        execution.side == riskbook::Side::Buy
            ? "Buy"
            : "Sell";

    output
        << seed << ','
        << strategy << ','
        << side << ','
        << execution.parentQuantity << ','
        << execution.warmupSeconds << ','
        << execution.executionSeconds << ','
        << execution.market.arrivalRate << ','
        << execution.twapSlices << ','
        << config.povObservations << ','
        << config.participationBps << ','
        << metrics.executedQuantity << ','
        << metrics.unfilledQuantity << ','
        << metrics.childOrderCount << ','
        << metrics.tradeCount << ','
        << metrics.fillRate << ','
        << (metrics.unfilledQuantity == 0) << ',';

    writeOptional(output, metrics.arrivalMidpoint);
    output << ',';

    writeOptional(output, metrics.averageExecutionPrice);
    output << ',';

    writeOptional(output, metrics.executionCostDollars);
    output << ',';

    writeOptional(output, metrics.executionCostBps);
    output << ',';

    writeOptional(output, metrics.externalTradedVolume);
    output << ',';

    writeOptional(
        output,
        metrics.realizedParticipationRate
    );

    if (includeShortfall) {
        output << ',';

        writeOptional(
            output,
            metrics.terminalMidpoint
        );

        output << ',';

        writeOptional(
            output,
            metrics.opportunityCostDollars
        );

        output << ',';

        writeOptional(
            output,
            metrics.opportunityCostBps
        );

        output << ',';

        writeOptional(
            output,
            metrics.implementationShortfallDollars
        );

        output << ',';

        writeOptional(
            output,
            metrics.implementationShortfallBps
        );
    }

    output << '\n';
}

void writeComparison(
    std::ostream& output,
    const riskbook::StrategyComparison& result,
    const riskbook::StrategyExperimentConfig& config,
    bool includeShortfall
) {
    writeStrategy(
        output,
        result.seed,
        "Immediate",
        result.immediate,
        config,
        includeShortfall
    );

    writeStrategy(
        output,
        result.seed,
        "TWAP",
        result.twap,
        config,
        includeShortfall
    );

    writeStrategy(
        output,
        result.seed,
        "POV",
        result.pov,
        config,
        includeShortfall
    );
}

} // namespace

int main(int argc, char* argv[]) {
    try {
        if (argc < 2 || argc > 4) {
            std::cerr
                << "Usage: riskbook_strategy_experiments "
                << "<output.csv> "
                << "[baseline|participation|boundary|"
                << "order-size|market-activity] "
                << "[--shortfall]\n";

            return 1;
        }

        std::string_view mode = "baseline";

        bool includeShortfall = false;

        if (argc >= 3) {
            const std::string_view argument = argv[2];

            if (argument == "--shortfall") {
                includeShortfall = true;
            } else {
                mode = argument;
            }
        }

        if (argc == 4) {
            const std::string_view option = argv[3];

            if (includeShortfall || option != "--shortfall") {
                throw std::invalid_argument(
                    "Expected an experiment mode followed by --shortfall"
                );
            }

            includeShortfall = true;
        }

        const auto configurations =
            buildConfigurations(mode);

        for (const auto& config : configurations) {
            if (!config.isValid()) {
                throw std::invalid_argument(
                    "Invalid experiment configuration"
                );
            }
        }

        std::ofstream output{argv[1]};

        if (!output) {
            throw std::runtime_error(
                "Unable to open output CSV file"
            );
        }

        output.exceptions(
            std::ios::failbit | std::ios::badbit
        );

        output.imbue(std::locale::classic());

        output << std::setprecision(
            std::numeric_limits<long double>::max_digits10
        );

        writeHeader(output, includeShortfall);

        std::uint64_t completedExperiments = 0;
        std::uint64_t fullyCompletedTriples = 0;

        std::cout
            << "RiskBook | Strategy Experiments\n";

        std::cout
            << "Experiment mode: "
            << mode << '\n';

        std::cout
            << "Dataset format: "
            << (
                includeShortfall
                    ? "Implementation shortfall"
                    : "Standard"
            )
            << '\n';

        std::cout
            << "CSV columns: "
            << (includeShortfall ? 27 : 22)
            << '\n';

        std::cout
            << "Configurations: "
            << configurations.size() << '\n';

        std::cout
            << "Seeds per configuration: "
            << lastSeed - firstSeed + 1 << '\n';

        for (const auto& config : configurations) {
            const riskbook::StrategyExperiment experiment{
                config
            };

            std::uint64_t configurationCompleted = 0;

            std::cout
                << "\nParent quantity: "
                << config.execution.parentQuantity
                << '\n'
                << "Arrival rate: "
                << config.execution.market.arrivalRate
                << " events/second\n"
                << "Execution duration: "
                << config.execution.executionSeconds
                << " seconds\n"
                << "Participation target: "
                << config.participationBps / 100.0
                << "%\n";

            for (std::uint64_t seed = firstSeed;
                 seed <= lastSeed;
                 ++seed) {
                const auto result = experiment.run(seed);

                writeComparison(
                    output,
                    result,
                    config,
                    includeShortfall
                );

                ++completedExperiments;

                if (result.allFullyFilled()) {
                    ++fullyCompletedTriples;
                    ++configurationCompleted;
                }
            }

            std::cout
                << "Fully completed triples: "
                << configurationCompleted
                << " / "
                << lastSeed - firstSeed + 1
                << '\n';

            std::cout
                << "Total matched experiments completed: "
                << completedExperiments
                << '\n';
        }

        output.close();

        std::cout << "\n=== Experiment Summary ===\n";

        std::cout
            << "Experiment mode: "
            << mode << '\n';

        std::cout
            << "Configurations: "
            << configurations.size() << '\n';

        std::cout
            << "Matched experiments: "
            << completedExperiments << '\n';

        std::cout
            << "Strategy simulations: "
            << completedExperiments * 3 << '\n';

        std::cout
            << "Fully completed triples: "
            << fullyCompletedTriples << '\n';

        std::cout
            << "CSV rows: "
            << completedExperiments * 3 << '\n';

        std::cout
            << "Output file: "
            << argv[1] << '\n';

        return 0;
    } catch (const std::exception& error) {
        std::cerr
            << "Strategy experiments failed: "
            << error.what() << '\n';

        return 1;
    }
}
