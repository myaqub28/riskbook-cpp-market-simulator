#include "riskbook/ExecutionExperiment.hpp"

#include <gtest/gtest.h>

#include <limits>
#include <stdexcept>

namespace riskbook {
namespace {
TEST(ExecutionExperimentTest, AcceptsDefaultConfiguration) {
    const ExecutionExperimentConfig config{};

    EXPECT_TRUE(config.isValid());

    EXPECT_EQ(config.parentQuantity, 10000);
    EXPECT_EQ(config.twapSlices, 12u);
    EXPECT_EQ(config.side, Side::Buy);
}

TEST(ExecutionExperimentTest, RejectsZeroParentQuantity) {
    ExecutionExperimentConfig config{};

    config.parentQuantity = 0;

    EXPECT_FALSE(config.isValid());

    EXPECT_THROW(
        (ExecutionExperiment{config}),
        std::invalid_argument
    );
}

TEST(ExecutionExperimentTest, RejectsExcessiveSlices) {
    ExecutionExperimentConfig config{};

    config.parentQuantity = 5;
    config.twapSlices = 12;

    EXPECT_FALSE(config.isValid());

    EXPECT_THROW(
        (ExecutionExperiment{config}),
        std::invalid_argument
    );
}

TEST(ExecutionExperimentTest, RejectsNegativeWarmup) {
    ExecutionExperimentConfig config{};

    config.warmupSeconds = -1.0;

    EXPECT_FALSE(config.isValid());
}

TEST(ExecutionExperimentTest, RejectsInfiniteDuration) {
    ExecutionExperimentConfig config{};

    config.executionSeconds =
        std::numeric_limits<double>::infinity();

    EXPECT_FALSE(config.isValid());
}

TEST(ExecutionExperimentTest, RejectsZeroSlices) {
    ExecutionExperimentConfig config{};

    config.twapSlices = 0;

    EXPECT_FALSE(config.isValid());
}

TEST(ExecutionExperimentTest, RunsPairedExperiment) {
    const ExecutionExperimentConfig config{};

    const ExecutionExperiment experiment{config};

    const auto result = experiment.run(42);

    EXPECT_EQ(result.seed, 42u);

    EXPECT_EQ(result.immediate.requestedQuantity, 10000);
    EXPECT_EQ(result.twap.requestedQuantity, 10000);

    EXPECT_EQ(result.immediate.childOrderCount, 1u);
    EXPECT_EQ(result.twap.childOrderCount, 12u);

    EXPECT_EQ(
        result.immediate.arrivalMidpoint,
        result.twap.arrivalMidpoint
    );
}

TEST(ExecutionExperimentTest, ReproducesIdenticalSeedResults) {
    const ExecutionExperimentConfig config{};

    const ExecutionExperiment experiment{config};

    const auto first = experiment.run(42);
    const auto second = experiment.run(42);

    EXPECT_EQ(
        first.immediate.executedQuantity,
        second.immediate.executedQuantity
    );

    EXPECT_EQ(
        first.twap.executedQuantity,
        second.twap.executedQuantity
    );

    EXPECT_EQ(
        first.immediate.executionCostDollars,
        second.immediate.executionCostDollars
    );

    EXPECT_EQ(
        first.twap.executionCostDollars,
        second.twap.executionCostDollars
    );

    EXPECT_EQ(
        first.savingsDollars(),
        second.savingsDollars()
    );

    EXPECT_EQ(
        first.savingsBps(),
        second.savingsBps()
    );
}

TEST(ExecutionExperimentTest, IdenticalSchedulesProduceEqualResults) {
    ExecutionExperimentConfig config{};

    config.twapSlices = 1;

    const ExecutionExperiment experiment{config};

    const auto result = experiment.run(42);

    EXPECT_EQ(
        result.immediate.executedQuantity,
        result.twap.executedQuantity
    );

    EXPECT_EQ(
        result.immediate.tradeCount,
        result.twap.tradeCount
    );

    EXPECT_EQ(
        result.immediate.averageExecutionPrice,
        result.twap.averageExecutionPrice
    );

    EXPECT_EQ(
        result.immediate.executionCostDollars,
        result.twap.executionCostDollars
    );

    ASSERT_TRUE(result.savingsDollars().has_value());

    EXPECT_NEAR(
        *result.savingsDollars(),
        0.0L,
        1e-9L
    );
}

} // namespace
} // namespace riskbook