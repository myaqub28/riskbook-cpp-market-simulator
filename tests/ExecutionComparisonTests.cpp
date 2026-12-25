#include "riskbook/ExecutionComparison.hpp"

#include <gtest/gtest.h>

#include <optional>

namespace riskbook {
namespace {
ExecutionComparison makeFilledComparison() {
    ExecutionComparison comparison{};

    comparison.seed = 42;

    comparison.immediate.requestedQuantity = 10000;
    comparison.immediate.executedQuantity = 10000;
    comparison.immediate.unfilledQuantity = 0;
    comparison.immediate.fillRate = 1.0;

    comparison.twap.requestedQuantity = 10000;
    comparison.twap.executedQuantity = 10000;
    comparison.twap.unfilledQuantity = 0;
    comparison.twap.fillRate = 1.0;

    comparison.immediate.executionCostDollars = 672.17L;
    comparison.twap.executionCostDollars = 540.34L;

    comparison.immediate.executionCostBps = 6.722708L;
    comparison.twap.executionCostBps = 5.404211L;

    return comparison;
}

TEST(ExecutionComparisonTest, DefaultComparisonIsIncomplete) {
    const ExecutionComparison comparison{};

    EXPECT_FALSE(comparison.bothFullyFilled());

    EXPECT_FALSE(comparison.savingsDollars().has_value());
    EXPECT_FALSE(comparison.savingsBps().has_value());
}

TEST(ExecutionComparisonTest, RecognizesFullyFilledStrategies) {
    const auto comparison = makeFilledComparison();

    EXPECT_TRUE(comparison.bothFullyFilled());
}

TEST(ExecutionComparisonTest, DetectsPartialImmediateExecution) {
    auto comparison = makeFilledComparison();

    comparison.immediate.executedQuantity = 8000;
    comparison.immediate.unfilledQuantity = 2000;
    comparison.immediate.fillRate = 0.8;

    EXPECT_FALSE(comparison.bothFullyFilled());
}

TEST(ExecutionComparisonTest, DetectsPartialTwapExecution) {
    auto comparison = makeFilledComparison();

    comparison.twap.executedQuantity = 7500;
    comparison.twap.unfilledQuantity = 2500;
    comparison.twap.fillRate = 0.75;

    EXPECT_FALSE(comparison.bothFullyFilled());
}

TEST(ExecutionComparisonTest, RejectsDifferentTargetQuantities) {
    auto comparison = makeFilledComparison();

    comparison.twap.requestedQuantity = 5000;
    comparison.twap.executedQuantity = 5000;

    EXPECT_FALSE(comparison.bothFullyFilled());

    EXPECT_FALSE(comparison.savingsDollars().has_value());
    EXPECT_FALSE(comparison.savingsBps().has_value());
}

TEST(ExecutionComparisonTest, CalculatesPositiveDollarSavings) {
    const auto comparison = makeFilledComparison();

    const auto savings = comparison.savingsDollars();

    ASSERT_TRUE(savings.has_value());

    EXPECT_NEAR(*savings, 131.83L, 1e-9L);
}

TEST(ExecutionComparisonTest, CalculatesNegativeDollarSavings) {
    auto comparison = makeFilledComparison();

    comparison.immediate.executionCostDollars = 400.0L;
    comparison.twap.executionCostDollars = 550.0L;

    const auto savings = comparison.savingsDollars();

    ASSERT_TRUE(savings.has_value());

    EXPECT_NEAR(*savings, -150.0L, 1e-9L);
}

TEST(ExecutionComparisonTest, CalculatesZeroDollarSavings) {
    auto comparison = makeFilledComparison();

    comparison.immediate.executionCostDollars = 500.0L;
    comparison.twap.executionCostDollars = 500.0L;

    const auto savings = comparison.savingsDollars();

    ASSERT_TRUE(savings.has_value());

    EXPECT_NEAR(*savings, 0.0L, 1e-9L);
}

TEST(ExecutionComparisonTest, CalculatesPositiveBpsSavings) {
    const auto comparison = makeFilledComparison();

    const auto savings = comparison.savingsBps();

    ASSERT_TRUE(savings.has_value());

    EXPECT_NEAR(*savings, 1.318497L, 1e-9L);
}

TEST(ExecutionComparisonTest, CalculatesNegativeBpsSavings) {
    auto comparison = makeFilledComparison();

    comparison.immediate.executionCostBps = 3.5L;
    comparison.twap.executionCostBps = 5.0L;

    const auto savings = comparison.savingsBps();

    ASSERT_TRUE(savings.has_value());

    EXPECT_NEAR(*savings, -1.5L, 1e-9L);
}

TEST(ExecutionComparisonTest, HandlesMissingImmediateDollarCost) {
    auto comparison = makeFilledComparison();

    comparison.immediate.executionCostDollars = std::nullopt;

    EXPECT_FALSE(comparison.savingsDollars().has_value());
}

TEST(ExecutionComparisonTest, HandlesMissingTwapBpsCost) {
    auto comparison = makeFilledComparison();

    comparison.twap.executionCostBps = std::nullopt;

    EXPECT_FALSE(comparison.savingsBps().has_value());
}

TEST(ExecutionComparisonTest, RejectsSavingsForPartialFills) {
    auto comparison = makeFilledComparison();

    comparison.twap.executedQuantity = 5000;
    comparison.twap.unfilledQuantity = 5000;
    comparison.twap.fillRate = 0.5;

    EXPECT_FALSE(comparison.savingsDollars().has_value());
    EXPECT_FALSE(comparison.savingsBps().has_value());
}

TEST(ExecutionComparisonTest, HandlesNegativeExecutionCosts) {
    auto comparison = makeFilledComparison();

    comparison.immediate.executionCostDollars = -50.0L;
    comparison.twap.executionCostDollars = -125.0L;

    comparison.immediate.executionCostBps = -0.5L;
    comparison.twap.executionCostBps = -1.25L;

    const auto dollars = comparison.savingsDollars();
    const auto bps = comparison.savingsBps();

    ASSERT_TRUE(dollars.has_value());
    ASSERT_TRUE(bps.has_value());

    EXPECT_NEAR(*dollars, 75.0L, 1e-9L);
    EXPECT_NEAR(*bps, 0.75L, 1e-9L);
}

} // namespace
} // namespace riskbook
