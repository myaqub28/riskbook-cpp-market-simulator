#include "riskbook/SimulationConfig.hpp"

#include <gtest/gtest.h>

#include <limits>

namespace riskbook {
namespace {
TEST(SimulationConfigTest, DefaultConfigurationIsValid) {
    const SimulationConfig config;

    EXPECT_TRUE(config.isValid());
    EXPECT_EQ(config.seed, 42u);
    EXPECT_EQ(config.referencePrice, 10000);
}

TEST(SimulationConfigTest, CalculatesLimitOrderProbability) {
    const SimulationConfig config;

    EXPECT_NEAR(config.limitOrderProbability(), 0.60, 1e-12);
}

TEST(SimulationConfigTest, RejectsInvalidReferencePrice) {
    SimulationConfig config;

    config.referencePrice = 0;

    EXPECT_FALSE(config.isValid());
}

TEST(SimulationConfigTest, RejectsInvalidQuantityRange) {
    SimulationConfig config;

    config.minQuantity = 100;
    config.maxQuantity = 50;

    EXPECT_FALSE(config.isValid());
}

TEST(SimulationConfigTest, RejectsZeroArrivalRate) {
    SimulationConfig config;

    config.arrivalRate = 0.0;

    EXPECT_FALSE(config.isValid());
}

TEST(SimulationConfigTest, RejectsInvalidBuyProbability) {
    SimulationConfig config;

    config.buyProbability = 1.5;

    EXPECT_FALSE(config.isValid());
}

TEST(SimulationConfigTest, RejectsExcessiveEventProbabilities) {
    SimulationConfig config;

    config.marketOrderProbability = 0.80;
    config.cancellationProbability = 0.40;

    EXPECT_FALSE(config.isValid());
}

TEST(SimulationConfigTest, AllowsZeroLimitOrderProbability) {
    SimulationConfig config;

    config.marketOrderProbability = 0.75;
    config.cancellationProbability = 0.25;

    EXPECT_TRUE(config.isValid());
    EXPECT_NEAR(config.limitOrderProbability(), 0.0, 1e-12);
}

TEST(SimulationConfigTest, RejectsExcessivePriceOffset) {
    SimulationConfig config;

    config.maxPriceOffset = config.referencePrice;

    EXPECT_FALSE(config.isValid());
}

TEST(SimulationConfigTest, RejectsInfiniteArrivalRate) {
    SimulationConfig config;

    config.arrivalRate = std::numeric_limits<double>::infinity();

    EXPECT_FALSE(config.isValid());
}

TEST(SimulationConfigTest, RejectsPriceOffsetOverflow) {
    SimulationConfig config;

    config.referencePrice =
        std::numeric_limits<Price>::max();

    config.maxPriceOffset = 1;

    EXPECT_FALSE(config.isValid());
}

TEST(SimulationConfigTest, AcceptsMaximumSafeReferencePrice) {
    SimulationConfig config;

    config.maxPriceOffset = 10;

    config.referencePrice =
        std::numeric_limits<Price>::max() - 10;

    EXPECT_TRUE(config.isValid());
}

} // namespace
} // namespace riskbook