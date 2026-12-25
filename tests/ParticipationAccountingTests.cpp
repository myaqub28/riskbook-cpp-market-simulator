#include "riskbook/ExecutionMetrics.hpp"
#include "riskbook/MarketSimulator.hpp"
#include "riskbook/ParentOrder.hpp"
#include "riskbook/PovExecutor.hpp"
#include "riskbook/PovStrategy.hpp"
#include "riskbook/SimulationConfig.hpp"
#include "riskbook/TwapExecutor.hpp"
#include "riskbook/TwapStrategy.hpp"

#include <gtest/gtest.h>

namespace riskbook {
namespace {

constexpr double warmupSeconds = 60.0;
constexpr double executionSeconds = 120.0;

SimulationConfig makeParticipationConfig() {
    SimulationConfig config{};

    config.seed = 42;
    config.arrivalRate = 100.0;

    return config;
}

ParentOrder makeParticipationParent() {
    return ParentOrder{
        1,
        Side::Buy,
        10000
    };
}

TEST(ParticipationAccountingTest, ImmediateExcludesWarmupVolume) {
    const auto config = makeParticipationConfig();

    MarketSimulator reference{config};
    MarketSimulator simulator{config};

    reference.advanceTo(warmupSeconds);

    const Quantity warmupVolume =
        reference.stats().tradedVolume;

    ASSERT_GT(warmupVolume, 0);

    const TwapExecutor executor{
        TwapStrategy{executionSeconds, 1}
    };

    const auto report = executor.execute(
        simulator,
        makeParticipationParent(),
        warmupSeconds
    );

    ASSERT_TRUE(report.externalTradedVolume.has_value());

    EXPECT_EQ(
        *report.externalTradedVolume,
        simulator.stats().tradedVolume - warmupVolume
    );
}

TEST(ParticipationAccountingTest, TwapExcludesWarmupVolume) {
    const auto config = makeParticipationConfig();

    MarketSimulator reference{config};
    MarketSimulator simulator{config};

    reference.advanceTo(warmupSeconds);

    const Quantity warmupVolume =
        reference.stats().tradedVolume;

    ASSERT_GT(warmupVolume, 0);

    const TwapExecutor executor{
        TwapStrategy{executionSeconds, 12}
    };

    const auto report = executor.execute(
        simulator,
        makeParticipationParent(),
        warmupSeconds
    );

    ASSERT_TRUE(report.externalTradedVolume.has_value());

    EXPECT_EQ(
        *report.externalTradedVolume,
        simulator.stats().tradedVolume - warmupVolume
    );
}

TEST(ParticipationAccountingTest, PovExcludesWarmupVolume) {
    const auto config = makeParticipationConfig();

    MarketSimulator reference{config};
    MarketSimulator simulator{config};

    reference.advanceTo(warmupSeconds);

    const Quantity warmupVolume =
        reference.stats().tradedVolume;

    ASSERT_GT(warmupVolume, 0);

    const PovExecutor executor{
        PovStrategy{1000},
        executionSeconds,
        12
    };

    const auto report = executor.execute(
        simulator,
        makeParticipationParent(),
        warmupSeconds
    );

    ASSERT_TRUE(report.externalTradedVolume.has_value());

    EXPECT_EQ(
        *report.externalTradedVolume,
        simulator.stats().tradedVolume - warmupVolume
    );
}

TEST(ParticipationAccountingTest, ImmediateMeasuresFullWindow) {
    MarketSimulator simulator{
        makeParticipationConfig()
    };

    const TwapExecutor executor{
        TwapStrategy{executionSeconds, 1}
    };

    const auto report = executor.execute(
        simulator,
        makeParticipationParent(),
        warmupSeconds
    );

    EXPECT_DOUBLE_EQ(
        simulator.currentTime(),
        warmupSeconds + executionSeconds
    );

    EXPECT_DOUBLE_EQ(
        report.endTime,
        simulator.currentTime()
    );

    ASSERT_TRUE(report.externalTradedVolume.has_value());

    EXPECT_GT(*report.externalTradedVolume, 0);
}

TEST(ParticipationAccountingTest, TwapMeasuresFullWindow) {
    MarketSimulator simulator{
        makeParticipationConfig()
    };

    const TwapExecutor executor{
        TwapStrategy{executionSeconds, 12}
    };

    const auto report = executor.execute(
        simulator,
        makeParticipationParent(),
        warmupSeconds
    );

    EXPECT_DOUBLE_EQ(
        simulator.currentTime(),
        warmupSeconds + executionSeconds
    );

    EXPECT_DOUBLE_EQ(
        report.endTime,
        simulator.currentTime()
    );

    ASSERT_TRUE(report.externalTradedVolume.has_value());

    EXPECT_GT(*report.externalTradedVolume, 0);
}

TEST(ParticipationAccountingTest, PovMeasuresFullWindowAfterCompletion) {
    MarketSimulator simulator{
        makeParticipationConfig()
    };

    const ParentOrder parent{
        1,
        Side::Buy,
        100
    };

    const PovExecutor executor{
        PovStrategy{1000},
        executionSeconds,
        12
    };

    const auto report = executor.execute(
        simulator,
        parent,
        warmupSeconds
    );

    const auto metrics =
        ExecutionMetrics::calculate(report);

    ASSERT_EQ(metrics.executedQuantity, 100);

    EXPECT_DOUBLE_EQ(
        simulator.currentTime(),
        warmupSeconds + executionSeconds
    );

    ASSERT_TRUE(metrics.externalTradedVolume.has_value());

    EXPECT_GT(*metrics.externalTradedVolume, 0);

    ASSERT_TRUE(
        metrics.realizedParticipationRate.has_value()
    );

    EXPECT_LT(
        *metrics.realizedParticipationRate,
        0.10L
    );
}

TEST(ParticipationAccountingTest, PovRespectsParticipationTarget) {
    MarketSimulator simulator{
        makeParticipationConfig()
    };

    const PovExecutor executor{
        PovStrategy{1000},
        executionSeconds,
        12
    };

    const auto report = executor.execute(
        simulator,
        makeParticipationParent(),
        warmupSeconds
    );

    const auto metrics =
        ExecutionMetrics::calculate(report);

    ASSERT_TRUE(metrics.externalTradedVolume.has_value());

    ASSERT_TRUE(
        metrics.realizedParticipationRate.has_value()
    );

    const Quantity maximumTarget =
        *metrics.externalTradedVolume / 10;

    EXPECT_LE(
        metrics.executedQuantity,
        maximumTarget
    );

    EXPECT_LE(
        *metrics.realizedParticipationRate,
        0.10L
    );
}

TEST(ParticipationAccountingTest, PreservesVolumeThroughMetrics) {
    MarketSimulator simulator{
        makeParticipationConfig()
    };

    const PovExecutor executor{
        PovStrategy{1000},
        executionSeconds,
        12
    };

    const auto report = executor.execute(
        simulator,
        makeParticipationParent(),
        warmupSeconds
    );

    const auto metrics =
        ExecutionMetrics::calculate(report);

    ASSERT_TRUE(report.externalTradedVolume.has_value());

    ASSERT_GT(*report.externalTradedVolume, 0);

    EXPECT_EQ(
        metrics.externalTradedVolume,
        report.externalTradedVolume
    );

    ASSERT_TRUE(
        metrics.realizedParticipationRate.has_value()
    );

    const long double expectedRate =
        static_cast<long double>(
            metrics.executedQuantity
        ) /
        static_cast<long double>(
            *report.externalTradedVolume
        );

    EXPECT_NEAR(
        *metrics.realizedParticipationRate,
        expectedRate,
        1e-12L
    );
}

} // namespace
} // namespace riskbook