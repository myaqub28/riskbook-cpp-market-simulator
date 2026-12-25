#include "riskbook/PovStrategy.hpp"

#include <gtest/gtest.h>

#include <limits>
#include <stdexcept>

namespace riskbook {
namespace {
TEST(PovStrategyTest, AcceptsValidParticipationRate) {
    const PovStrategy strategy{1000};

    EXPECT_EQ(strategy.participationBps(), 1000);
}

TEST(PovStrategyTest, AcceptsMinimumParticipationRate) {
    const PovStrategy strategy{1};

    EXPECT_EQ(strategy.participationBps(), 1);
}

TEST(PovStrategyTest, AcceptsMaximumParticipationRate) {
    const PovStrategy strategy{10000};

    EXPECT_EQ(strategy.participationBps(), 10000);
}

TEST(PovStrategyTest, RejectsZeroParticipationRate) {
    EXPECT_THROW(
        (PovStrategy{0}),
        std::invalid_argument
    );
}

TEST(PovStrategyTest, RejectsNegativeParticipationRate) {
    EXPECT_THROW(
        (PovStrategy{-100}),
        std::invalid_argument
    );
}

TEST(PovStrategyTest, RejectsParticipationAboveMaximum) {
    EXPECT_THROW(
        (PovStrategy{10001}),
        std::invalid_argument
    );
}

TEST(PovStrategyTest, ZeroVolumeProducesZeroTarget) {
    const PovStrategy strategy{1000};

    EXPECT_EQ(strategy.targetQuantity(0), 0);
}

TEST(PovStrategyTest, CalculatesTenPercentParticipation) {
    const PovStrategy strategy{1000};

    EXPECT_EQ(strategy.targetQuantity(25000), 2500);
}

TEST(PovStrategyTest, CalculatesFractionalParticipationRate) {
    const PovStrategy strategy{1250};

    EXPECT_EQ(strategy.targetQuantity(1000), 125);
}

TEST(PovStrategyTest, RoundsDownFractionalShares) {
    const PovStrategy strategy{1500};

    EXPECT_EQ(strategy.targetQuantity(25375), 3806);
}

TEST(PovStrategyTest, PreservesCumulativeVolumeRounding) {
    const PovStrategy strategy{1000};

    EXPECT_EQ(strategy.targetQuantity(5), 0);
    EXPECT_EQ(strategy.targetQuantity(10), 1);
    EXPECT_EQ(strategy.targetQuantity(15), 1);
    EXPECT_EQ(strategy.targetQuantity(20), 2);
}

TEST(PovStrategyTest, RejectsNegativeExternalVolume) {
    const PovStrategy strategy{1000};

    EXPECT_THROW(
        static_cast<void>(strategy.targetQuantity(-1)),
        std::invalid_argument
    );
}

TEST(PovStrategyTest, HandlesMaximumVolumeAtFullParticipation) {
    const PovStrategy strategy{10000};

    const Quantity maximum =
        std::numeric_limits<Quantity>::max();

    EXPECT_EQ(strategy.targetQuantity(maximum), maximum);
}

TEST(PovStrategyTest, HandlesMaximumVolumeAtHalfParticipation) {
    const PovStrategy strategy{5000};

    const Quantity maximum =
        std::numeric_limits<Quantity>::max();

    EXPECT_EQ(strategy.targetQuantity(maximum), maximum / 2);
}

TEST(PovStrategyTest, HandlesMaximumVolumeAtMinimumParticipation) {
    const PovStrategy strategy{1};

    const Quantity maximum =
        std::numeric_limits<Quantity>::max();

    EXPECT_EQ(strategy.targetQuantity(maximum), maximum / 10000);
}

TEST(PovStrategyTest, CalculatesRequiredChildQuantity) {
    const PovStrategy strategy{1000};

    EXPECT_EQ(
        strategy.nextChildQuantity(10000, 2200, 30000),
        800
    );
}

TEST(PovStrategyTest, ReturnsZeroWhenTargetAlreadyReached) {
    const PovStrategy strategy{1000};

    EXPECT_EQ(
        strategy.nextChildQuantity(10000, 3000, 30000),
        0
    );

    EXPECT_EQ(
        strategy.nextChildQuantity(10000, 3500, 30000),
        0
    );
}

TEST(PovStrategyTest, CapsChildAtRemainingParentQuantity) {
    const PovStrategy strategy{1000};

    EXPECT_EQ(
        strategy.nextChildQuantity(10000, 9700, 200000),
        300
    );
}

TEST(PovStrategyTest, ReturnsZeroForCompletedParent) {
    const PovStrategy strategy{1000};

    EXPECT_EQ(
        strategy.nextChildQuantity(10000, 10000, 200000),
        0
    );
}

TEST(PovStrategyTest, RejectsInvalidParentQuantity) {
    const PovStrategy strategy{1000};

    EXPECT_THROW(
        static_cast<void>(
            strategy.nextChildQuantity(0, 0, 1000)
        ),
        std::invalid_argument
    );

    EXPECT_THROW(
        static_cast<void>(
            strategy.nextChildQuantity(-1, 0, 1000)
        ),
        std::invalid_argument
    );
}

TEST(PovStrategyTest, RejectsInvalidExecutedQuantity) {
    const PovStrategy strategy{1000};

    EXPECT_THROW(
        static_cast<void>(
            strategy.nextChildQuantity(1000, -1, 5000)
        ),
        std::invalid_argument
    );

    EXPECT_THROW(
        static_cast<void>(
            strategy.nextChildQuantity(1000, 1001, 5000)
        ),
        std::invalid_argument
    );
}

TEST(PovStrategyTest, RejectsNegativeVolumeForChildCalculation) {
    const PovStrategy strategy{1000};

    EXPECT_THROW(
        static_cast<void>(
            strategy.nextChildQuantity(1000, 0, -1)
        ),
        std::invalid_argument
    );
}

} // namespace
} // namespace riskbook
