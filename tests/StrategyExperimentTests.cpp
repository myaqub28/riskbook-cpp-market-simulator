#include "riskbook/StrategyExperiment.hpp"

#include "riskbook/ExecutionExperiment.hpp"
#include "riskbook/ExecutionMetrics.hpp"
#include "riskbook/MarketSimulator.hpp"
#include "riskbook/PovExecutor.hpp"
#include "riskbook/PovStrategy.hpp"
#include "riskbook/TwapExecutor.hpp"
#include "riskbook/TwapStrategy.hpp"

#include <gtest/gtest.h>

#include <limits>
#include <stdexcept>

namespace riskbook {
namespace {

void expectEqualMetrics(
    const ExecutionMetrics& first,
    const ExecutionMetrics& second
) {
    EXPECT_EQ(
        first.requestedQuantity,
        second.requestedQuantity
    );

    EXPECT_EQ(
        first.executedQuantity,
        second.executedQuantity
    );

    EXPECT_EQ(
        first.unfilledQuantity,
        second.unfilledQuantity
    );

    EXPECT_EQ(
        first.childOrderCount,
        second.childOrderCount
    );

    EXPECT_EQ(first.tradeCount, second.tradeCount);

    EXPECT_DOUBLE_EQ(first.fillRate, second.fillRate);

    EXPECT_EQ(
        first.averageExecutionPrice,
        second.averageExecutionPrice
    );

    EXPECT_EQ(
        first.arrivalMidpoint,
        second.arrivalMidpoint
    );

    EXPECT_EQ(
        first.executionCostDollars,
        second.executionCostDollars
    );

    EXPECT_EQ(
        first.executionCostBps,
        second.executionCostBps
    );

    EXPECT_EQ(
        first.externalTradedVolume,
        second.externalTradedVolume
    );

    EXPECT_EQ(
        first.realizedParticipationRate,
        second.realizedParticipationRate
    );

        EXPECT_EQ(
        first.terminalMidpoint,
        second.terminalMidpoint
    );

    EXPECT_EQ(
        first.opportunityCostDollars,
        second.opportunityCostDollars
    );

    EXPECT_EQ(
        first.opportunityCostBps,
        second.opportunityCostBps
    );

    EXPECT_EQ(
        first.implementationShortfallDollars,
        second.implementationShortfallDollars
    );

    EXPECT_EQ(
        first.implementationShortfallBps,
        second.implementationShortfallBps
    );
}

void expectQuantityConservation(
    const ExecutionMetrics& metrics
) {
    EXPECT_GT(metrics.requestedQuantity, 0);

    EXPECT_GE(metrics.executedQuantity, 0);
    EXPECT_GE(metrics.unfilledQuantity, 0);

    EXPECT_LE(
        metrics.executedQuantity,
        metrics.requestedQuantity
    );

    EXPECT_EQ(
        metrics.executedQuantity +
            metrics.unfilledQuantity,
        metrics.requestedQuantity
    );

    EXPECT_GE(metrics.fillRate, 0.0);
    EXPECT_LE(metrics.fillRate, 1.0);
}

void expectTerminalSnapshot(
    const ExecutionReport& report,
    MarketSimulator& simulator,
    double expectedEndTime
) {
    EXPECT_DOUBLE_EQ(
        report.endTime,
        expectedEndTime
    );

    EXPECT_DOUBLE_EQ(
        simulator.currentTime(),
        expectedEndTime
    );

    const auto expectedBid =
        simulator.orderBook().bestBid();

    const auto expectedAsk =
        simulator.orderBook().bestAsk();

    EXPECT_EQ(
        report.terminalBid,
        expectedBid
    );

    EXPECT_EQ(
        report.terminalAsk,
        expectedAsk
    );

    const auto metrics =
        ExecutionMetrics::calculate(report);

    if (expectedBid && expectedAsk) {
        ASSERT_TRUE(
            metrics.terminalMidpoint.has_value()
        );

        const long double expectedMidpoint =
            (
                static_cast<long double>(*expectedBid) +
                static_cast<long double>(*expectedAsk)
            ) / 200.0L;

        EXPECT_NEAR(
            *metrics.terminalMidpoint,
            expectedMidpoint,
            1e-10L
        );
    } else {
        EXPECT_FALSE(
            metrics.terminalMidpoint.has_value()
        );
    }
}

TEST(StrategyExperimentTest, AcceptsDefaultConfiguration) {
    const StrategyExperimentConfig config{};

    EXPECT_TRUE(config.isValid());

    EXPECT_NO_THROW(
        static_cast<void>(StrategyExperiment{config})
    );
}

TEST(StrategyExperimentTest, RejectsZeroParticipation) {
    StrategyExperimentConfig config{};

    config.participationBps = 0;

    EXPECT_FALSE(config.isValid());

    EXPECT_THROW(
        static_cast<void>(StrategyExperiment{config}),
        std::invalid_argument
    );
}

TEST(StrategyExperimentTest, RejectsNegativeParticipation) {
    StrategyExperimentConfig config{};

    config.participationBps = -100;

    EXPECT_FALSE(config.isValid());

    EXPECT_THROW(
        static_cast<void>(StrategyExperiment{config}),
        std::invalid_argument
    );
}

TEST(StrategyExperimentTest, RejectsExcessiveParticipation) {
    StrategyExperimentConfig config{};

    config.participationBps = 10001;

    EXPECT_FALSE(config.isValid());

    EXPECT_THROW(
        static_cast<void>(StrategyExperiment{config}),
        std::invalid_argument
    );
}

TEST(StrategyExperimentTest, AcceptsMinimumParticipation) {
    StrategyExperimentConfig config{};

    config.participationBps = 1;

    EXPECT_TRUE(config.isValid());

    EXPECT_NO_THROW(
        static_cast<void>(StrategyExperiment{config})
    );
}

TEST(StrategyExperimentTest, AcceptsMaximumParticipation) {
    StrategyExperimentConfig config{};

    config.participationBps = 10000;

    EXPECT_TRUE(config.isValid());

    EXPECT_NO_THROW(
        static_cast<void>(StrategyExperiment{config})
    );
}

TEST(StrategyExperimentTest, RejectsZeroObservations) {
    StrategyExperimentConfig config{};

    config.povObservations = 0;

    EXPECT_FALSE(config.isValid());

    EXPECT_THROW(
        static_cast<void>(StrategyExperiment{config}),
        std::invalid_argument
    );
}

TEST(StrategyExperimentTest, RejectsInvalidParentQuantity) {
    StrategyExperimentConfig config{};

    config.execution.parentQuantity = 0;

    EXPECT_FALSE(config.isValid());

    EXPECT_THROW(
        static_cast<void>(StrategyExperiment{config}),
        std::invalid_argument
    );
}

TEST(StrategyExperimentTest, RejectsInvalidMarketConfiguration) {
    StrategyExperimentConfig config{};

    config.execution.market.arrivalRate = 0.0;

    EXPECT_FALSE(config.isValid());

    EXPECT_THROW(
        static_cast<void>(StrategyExperiment{config}),
        std::invalid_argument
    );
}

TEST(StrategyExperimentTest, RejectsOverflowingTimeWindow) {
    StrategyExperimentConfig config{};

    config.execution.warmupSeconds =
        std::numeric_limits<double>::max();

    config.execution.executionSeconds =
        std::numeric_limits<double>::max();

    EXPECT_FALSE(config.isValid());

    EXPECT_THROW(
        static_cast<void>(StrategyExperiment{config}),
        std::invalid_argument
    );
}

TEST(StrategyExperimentTest, RunsThreeStrategies) {
    const StrategyExperimentConfig config{};

    const StrategyExperiment experiment{config};

    const auto result = experiment.run(42);

    EXPECT_EQ(result.seed, 42u);

    EXPECT_EQ(result.immediate.requestedQuantity, 10000);
    EXPECT_EQ(result.twap.requestedQuantity, 10000);
    EXPECT_EQ(result.pov.requestedQuantity, 10000);

    EXPECT_EQ(result.immediate.childOrderCount, 1u);
    EXPECT_EQ(result.twap.childOrderCount, 12u);

    EXPECT_GT(result.pov.childOrderCount, 0u);

    EXPECT_LE(
        result.pov.childOrderCount,
        config.povObservations
    );
}

TEST(StrategyExperimentTest, PreservesArrivalMidpoints) {
    const StrategyExperiment experiment{
        StrategyExperimentConfig{}
    };

    const auto result = experiment.run(42);

    ASSERT_TRUE(result.immediate.arrivalMidpoint.has_value());
    ASSERT_TRUE(result.twap.arrivalMidpoint.has_value());
    ASSERT_TRUE(result.pov.arrivalMidpoint.has_value());

    EXPECT_EQ(
        result.immediate.arrivalMidpoint,
        result.twap.arrivalMidpoint
    );

    EXPECT_EQ(
        result.immediate.arrivalMidpoint,
        result.pov.arrivalMidpoint
    );
}

TEST(StrategyExperimentTest, ReproducesIdenticalSeedResults) {
    const StrategyExperiment experiment{
        StrategyExperimentConfig{}
    };

    const auto first = experiment.run(42);
    const auto second = experiment.run(42);

    EXPECT_EQ(first.seed, second.seed);

    expectEqualMetrics(
        first.immediate,
        second.immediate
    );

    expectEqualMetrics(first.twap, second.twap);
    expectEqualMetrics(first.pov, second.pov);
}

TEST(StrategyExperimentTest, PreservesOriginalExperimentResults) {
    const StrategyExperimentConfig config{};

    const ExecutionExperiment original{
        config.execution
    };

    const StrategyExperiment extended{config};

    const auto baseline = original.run(42);
    const auto result = extended.run(42);

    expectEqualMetrics(
        baseline.immediate,
        result.immediate
    );

    expectEqualMetrics(
        baseline.twap,
        result.twap
    );
}

TEST(StrategyExperimentTest, ConservesParentQuantity) {
    const StrategyExperiment experiment{
        StrategyExperimentConfig{}
    };

    const auto result = experiment.run(42);

    expectQuantityConservation(result.immediate);
    expectQuantityConservation(result.twap);
    expectQuantityConservation(result.pov);
}

TEST(StrategyExperimentTest, SupportsSellOrders) {
    StrategyExperimentConfig config{};

    config.execution.side = Side::Sell;

    const StrategyExperiment experiment{config};

    const auto result = experiment.run(42);

    expectQuantityConservation(result.immediate);
    expectQuantityConservation(result.twap);
    expectQuantityConservation(result.pov);

    EXPECT_GT(result.immediate.executedQuantity, 0);
    EXPECT_GT(result.twap.executedQuantity, 0);
    EXPECT_GT(result.pov.executedQuantity, 0);

    EXPECT_EQ(
        result.immediate.arrivalMidpoint,
        result.twap.arrivalMidpoint
    );

    EXPECT_EQ(
        result.immediate.arrivalMidpoint,
        result.pov.arrivalMidpoint
    );

    const ExecutionExperiment original{
        config.execution
    };

    const auto baseline = original.run(42);

    expectEqualMetrics(
        baseline.immediate,
        result.immediate
    );

    expectEqualMetrics(
        baseline.twap,
        result.twap
    );
}

TEST(StrategyExperimentTest, RespectsConfiguredParticipation) {
    StrategyExperimentConfig config{};

    config.participationBps = 250;

    const StrategyExperiment experiment{config};

    const auto result = experiment.run(42);

    ASSERT_TRUE(
        result.pov.externalTradedVolume.has_value()
    );

    ASSERT_TRUE(
        result.pov.realizedParticipationRate.has_value()
    );

    const PovStrategy strategy{
        config.participationBps
    };

    const Quantity target = strategy.targetQuantity(
        *result.pov.externalTradedVolume
    );

    EXPECT_LE(
        result.pov.executedQuantity,
        target
    );

    EXPECT_LE(
        *result.pov.realizedParticipationRate,
        0.025L
    );
}

TEST(StrategyExperimentTest, PreservesIncompletePovExecution) {
    StrategyExperimentConfig config{};

    config.participationBps = 1;

    const StrategyExperiment experiment{config};

    const auto result = experiment.run(42);

    EXPECT_LT(
        result.pov.executedQuantity,
        result.pov.requestedQuantity
    );

    EXPECT_GT(result.pov.unfilledQuantity, 0);

    EXPECT_FALSE(result.allFullyFilled());

    EXPECT_FALSE(
        result.immediateVsPov().bothFullyFilled()
    );

    EXPECT_FALSE(
        result.twapVsPov().bothFullyFilled()
    );

    EXPECT_FALSE(
        result.immediateVsPov().savingsDollars().has_value()
    );

    EXPECT_FALSE(
        result.twapVsPov().savingsBps().has_value()
    );
}

TEST(StrategyExperimentTest, PreservesIndependentPairwiseComparisons) {
    StrategyExperimentConfig config{};

    config.participationBps = 1;

    const StrategyExperiment experiment{config};

    const auto result = experiment.run(42);

    ASSERT_FALSE(result.allFullyFilled());

    EXPECT_TRUE(
        result.immediateVsTwap().bothFullyFilled()
    );

    EXPECT_TRUE(
        result.immediateVsTwap().savingsDollars().has_value()
    );

    EXPECT_TRUE(
        result.immediateVsTwap().savingsBps().has_value()
    );

    EXPECT_FALSE(
        result.immediateVsPov().savingsDollars().has_value()
    );

    EXPECT_FALSE(
        result.twapVsPov().savingsDollars().has_value()
    );
}

TEST(StrategyExperimentTest, CalculatesPairwiseSavings) {
    const StrategyExperiment experiment{
        StrategyExperimentConfig{}
    };

    const auto result = experiment.run(42);

    ASSERT_TRUE(result.allFullyFilled());

    const auto immediateTwap =
        result.immediateVsTwap();

    const auto immediatePov =
        result.immediateVsPov();

    const auto twapPov =
        result.twapVsPov();

    ASSERT_TRUE(immediateTwap.savingsDollars().has_value());
    ASSERT_TRUE(immediatePov.savingsDollars().has_value());
    ASSERT_TRUE(twapPov.savingsDollars().has_value());

    ASSERT_TRUE(immediateTwap.savingsBps().has_value());
    ASSERT_TRUE(immediatePov.savingsBps().has_value());
    ASSERT_TRUE(twapPov.savingsBps().has_value());

    EXPECT_NEAR(
        *immediateTwap.savingsDollars(),
        *result.immediate.executionCostDollars -
            *result.twap.executionCostDollars,
        1e-9L
    );

    EXPECT_NEAR(
        *immediatePov.savingsDollars(),
        *result.immediate.executionCostDollars -
            *result.pov.executionCostDollars,
        1e-9L
    );

    EXPECT_NEAR(
        *twapPov.savingsDollars(),
        *result.twap.executionCostDollars -
            *result.pov.executionCostDollars,
        1e-9L
    );

    EXPECT_NEAR(
        *immediateTwap.savingsDollars() +
            *twapPov.savingsDollars(),
        *immediatePov.savingsDollars(),
        1e-9L
    );

    EXPECT_NEAR(
        *immediateTwap.savingsBps() +
            *twapPov.savingsBps(),
        *immediatePov.savingsBps(),
        1e-9L
    );
}

TEST(ShortfallIntegrationTest, ImmediateCapturesDeadlineQuotes) {
    const StrategyExperimentConfig config{};

    auto marketConfig = config.execution.market;
    marketConfig.seed = 42;

    MarketSimulator simulator{marketConfig};

    const ParentOrder parent{
        1,
        Side::Buy,
        1000
    };

    const double warmup =
        config.execution.warmupSeconds;

    const double duration =
        config.execution.executionSeconds;

    const double expectedEndTime =
        simulator.currentTime() + warmup + duration;

    const TwapExecutor executor{
        TwapStrategy{duration, 1}
    };

    const auto report =
        executor.execute(
            simulator,
            parent,
            warmup
        );

    ASSERT_EQ(report.executions.size(), 1u);

    expectTerminalSnapshot(
        report,
        simulator,
        expectedEndTime
    );

    const auto metrics =
        ExecutionMetrics::calculate(report);

    EXPECT_EQ(metrics.requestedQuantity, 1000);

    expectQuantityConservation(metrics);
}

TEST(ShortfallIntegrationTest, TwapCapturesDeadlineQuotes) {
    const StrategyExperimentConfig config{};

    auto marketConfig = config.execution.market;
    marketConfig.seed = 42;

    MarketSimulator simulator{marketConfig};

    const ParentOrder parent{
        1,
        Side::Buy,
        10000
    };

    const double warmup =
        config.execution.warmupSeconds;

    const double duration =
        config.execution.executionSeconds;

    const double expectedEndTime =
        simulator.currentTime() + warmup + duration;

    const TwapExecutor executor{
        TwapStrategy{
            duration,
            config.execution.twapSlices
        }
    };

    const auto report =
        executor.execute(
            simulator,
            parent,
            warmup
        );

    EXPECT_EQ(
        report.executions.size(),
        config.execution.twapSlices
    );

    expectTerminalSnapshot(
        report,
        simulator,
        expectedEndTime
    );

    const auto metrics =
        ExecutionMetrics::calculate(report);

    EXPECT_EQ(metrics.requestedQuantity, 10000);

    expectQuantityConservation(metrics);
}

TEST(ShortfallIntegrationTest, PovCapturesDeadlineQuotes) {
    const StrategyExperimentConfig config{};

    auto marketConfig = config.execution.market;
    marketConfig.seed = 42;

    MarketSimulator simulator{marketConfig};

    const ParentOrder parent{
        1,
        Side::Buy,
        10000
    };

    const double warmup =
        config.execution.warmupSeconds;

    const double duration =
        config.execution.executionSeconds;

    const double expectedEndTime =
        simulator.currentTime() + warmup + duration;

    const PovExecutor executor{
        PovStrategy{config.participationBps},
        duration,
        config.povObservations
    };

    const auto report =
        executor.execute(
            simulator,
            parent,
            warmup
        );

    EXPECT_LE(
        report.executions.size(),
        config.povObservations
    );

    expectTerminalSnapshot(
        report,
        simulator,
        expectedEndTime
    );

    const auto metrics =
        ExecutionMetrics::calculate(report);

    EXPECT_EQ(metrics.requestedQuantity, 10000);

    expectQuantityConservation(metrics);
}

TEST(ShortfallIntegrationTest, IncompletePovRetainsFinancialMeasurements) {
    StrategyExperimentConfig config{};

    config.participationBps = 1;

    const StrategyExperiment experiment{config};

    const auto result = experiment.run(42);

    const auto& metrics = result.pov;

    ASSERT_GT(metrics.unfilledQuantity, 0);

    ASSERT_TRUE(metrics.arrivalMidpoint.has_value());
    ASSERT_TRUE(metrics.terminalMidpoint.has_value());

    ASSERT_TRUE(metrics.opportunityCostDollars.has_value());
    ASSERT_TRUE(metrics.opportunityCostBps.has_value());

    ASSERT_TRUE(
        metrics.implementationShortfallDollars.has_value()
    );

    ASSERT_TRUE(
        metrics.implementationShortfallBps.has_value()
    );

    const long double expectedOpportunityCost =
        (
            *metrics.terminalMidpoint -
            *metrics.arrivalMidpoint
        ) *
        static_cast<long double>(
            metrics.unfilledQuantity
        );

    EXPECT_NEAR(
        *metrics.opportunityCostDollars,
        expectedOpportunityCost,
        1e-8L
    );

    const long double expectedShortfall =
        metrics.executionCostDollars.value_or(0.0L) +
        expectedOpportunityCost;

    EXPECT_NEAR(
        *metrics.implementationShortfallDollars,
        expectedShortfall,
        1e-8L
    );

    const long double benchmarkNotional =
        *metrics.arrivalMidpoint *
        static_cast<long double>(
            metrics.requestedQuantity
        );

    EXPECT_NEAR(
        *metrics.implementationShortfallBps,
        expectedShortfall /
            benchmarkNotional *
            10000.0L,
        1e-8L
    );

    EXPECT_FALSE(
        result.immediateVsPov().bothFullyFilled()
    );

    EXPECT_FALSE(
        result.immediateVsPov().savingsDollars().has_value()
    );
}

TEST(ShortfallIntegrationTest, IncompleteSellUsesCorrectDirection) {
    StrategyExperimentConfig config{};

    config.execution.side = Side::Sell;
    config.participationBps = 1;

    const StrategyExperiment experiment{config};

    const auto result = experiment.run(42);

    const auto& metrics = result.pov;

    ASSERT_GT(metrics.unfilledQuantity, 0);

    ASSERT_TRUE(metrics.arrivalMidpoint.has_value());
    ASSERT_TRUE(metrics.terminalMidpoint.has_value());

    ASSERT_TRUE(metrics.opportunityCostDollars.has_value());

    ASSERT_TRUE(
        metrics.implementationShortfallDollars.has_value()
    );

    const long double expectedOpportunityCost =
        (
            *metrics.arrivalMidpoint -
            *metrics.terminalMidpoint
        ) *
        static_cast<long double>(
            metrics.unfilledQuantity
        );

    EXPECT_NEAR(
        *metrics.opportunityCostDollars,
        expectedOpportunityCost,
        1e-8L
    );

    EXPECT_NEAR(
        *metrics.implementationShortfallDollars,
        metrics.executionCostDollars.value_or(0.0L) +
            expectedOpportunityCost,
        1e-8L
    );

    expectQuantityConservation(metrics);
}

TEST(ShortfallIntegrationTest, PreservesMatchedArrivalBenchmarks) {
    StrategyExperimentConfig config{};

    config.participationBps = 1;

    const StrategyExperiment experiment{config};

    const auto result = experiment.run(42);

    ASSERT_TRUE(result.immediate.arrivalMidpoint.has_value());
    ASSERT_TRUE(result.twap.arrivalMidpoint.has_value());
    ASSERT_TRUE(result.pov.arrivalMidpoint.has_value());

    EXPECT_EQ(
        result.immediate.arrivalMidpoint,
        result.twap.arrivalMidpoint
    );

    EXPECT_EQ(
        result.immediate.arrivalMidpoint,
        result.pov.arrivalMidpoint
    );

    EXPECT_EQ(
        result.immediate.requestedQuantity,
        result.twap.requestedQuantity
    );

    EXPECT_EQ(
        result.immediate.requestedQuantity,
        result.pov.requestedQuantity
    );

    EXPECT_TRUE(
        result.immediate.implementationShortfallBps.has_value()
    );

    EXPECT_TRUE(
        result.twap.implementationShortfallBps.has_value()
    );

    EXPECT_TRUE(
        result.pov.implementationShortfallBps.has_value()
    );
}

TEST(ShortfallIntegrationTest, ReproducesIncompleteExecutionShortfall) {
    StrategyExperimentConfig config{};

    config.participationBps = 1;

    const StrategyExperiment experiment{config};

    const auto first = experiment.run(42);
    const auto second = experiment.run(42);

    ASSERT_GT(first.pov.unfilledQuantity, 0);
    ASSERT_GT(second.pov.unfilledQuantity, 0);

    ASSERT_TRUE(
        first.pov.implementationShortfallDollars.has_value()
    );

    ASSERT_TRUE(
        second.pov.implementationShortfallDollars.has_value()
    );

    expectEqualMetrics(
        first.immediate,
        second.immediate
    );

    expectEqualMetrics(
        first.twap,
        second.twap
    );

    expectEqualMetrics(
        first.pov,
        second.pov
    );
}

} // namespace
} // namespace riskbook