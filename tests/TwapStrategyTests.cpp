#include "riskbook/TwapStrategy.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <limits>
#include <numeric>
#include <stdexcept>

namespace riskbook {
namespace {

TEST(TwapStrategyTest, AcceptsValidConfiguration) {
    const TwapStrategy strategy{1800.0, 6};

    EXPECT_DOUBLE_EQ(strategy.durationSeconds(), 1800.0);
    EXPECT_EQ(strategy.sliceCount(), 6u);
    EXPECT_DOUBLE_EQ(strategy.intervalSeconds(), 300.0);
}

TEST(TwapStrategyTest, RejectsZeroDuration) {
    EXPECT_THROW(
        (TwapStrategy{0.0, 5}),
        std::invalid_argument
    );
}

TEST(TwapStrategyTest, RejectsNegativeDuration) {
    EXPECT_THROW(
        (TwapStrategy{-100.0, 5}),
        std::invalid_argument
    );
}

TEST(TwapStrategyTest, RejectsInfiniteDuration) {
    EXPECT_THROW(
        (TwapStrategy{
            std::numeric_limits<double>::infinity(),
            5
        }),
        std::invalid_argument
    );
}

TEST(TwapStrategyTest, RejectsNaNDuration) {
    EXPECT_THROW(
        (TwapStrategy{
            std::numeric_limits<double>::quiet_NaN(),
            5
        }),
        std::invalid_argument
    );
}

TEST(TwapStrategyTest, RejectsZeroSlices) {
    EXPECT_THROW(
        (TwapStrategy{100.0, 0}),
        std::invalid_argument
    );
}

TEST(TwapStrategyTest, RejectsInvalidParentId) {
    const TwapStrategy strategy{60.0, 5};
    const ParentOrder parent{0, Side::Buy, 100};

    EXPECT_THROW(
        static_cast<void>(strategy.generateSchedule(parent)),
        std::invalid_argument
    );
}

TEST(TwapStrategyTest, RejectsZeroParentQuantity) {
    const TwapStrategy strategy{60.0, 5};
    const ParentOrder parent{1, Side::Buy, 0};

    EXPECT_THROW(
        static_cast<void>(strategy.generateSchedule(parent)),
        std::invalid_argument
    );
}

TEST(TwapStrategyTest, RejectsNegativeParentQuantity) {
    const TwapStrategy strategy{60.0, 5};
    const ParentOrder parent{1, Side::Sell, -100};

    EXPECT_THROW(
        static_cast<void>(strategy.generateSchedule(parent)),
        std::invalid_argument
    );
}

TEST(TwapStrategyTest, RejectsMoreSlicesThanShares) {
    const TwapStrategy strategy{60.0, 10};
    const ParentOrder parent{1, Side::Buy, 5};

    EXPECT_THROW(
        static_cast<void>(strategy.generateSchedule(parent)),
        std::invalid_argument
    );
}

TEST(TwapStrategyTest, GeneratesRequestedSliceCount) {
    const TwapStrategy strategy{1800.0, 6};
    const ParentOrder parent{1, Side::Buy, 10000};

    const auto schedule = strategy.generateSchedule(parent);

    EXPECT_EQ(schedule.size(), 6u);
}

TEST(TwapStrategyTest, DividesEvenQuantities) {
    const TwapStrategy strategy{600.0, 10};
    const ParentOrder parent{1, Side::Buy, 1000};

    const auto schedule = strategy.generateSchedule(parent);

    ASSERT_EQ(schedule.size(), 10u);

    for (const auto& child : schedule) {
        EXPECT_EQ(child.quantity, 100);
    }
}

TEST(TwapStrategyTest, DistributesRemainingShares) {
    const TwapStrategy strategy{1800.0, 6};
    const ParentOrder parent{1, Side::Buy, 10000};

    const auto schedule = strategy.generateSchedule(parent);

    ASSERT_EQ(schedule.size(), 6u);

    EXPECT_EQ(schedule[0].quantity, 1667);
    EXPECT_EQ(schedule[1].quantity, 1667);
    EXPECT_EQ(schedule[2].quantity, 1667);
    EXPECT_EQ(schedule[3].quantity, 1667);
    EXPECT_EQ(schedule[4].quantity, 1666);
    EXPECT_EQ(schedule[5].quantity, 1666);
}

TEST(TwapStrategyTest, PreservesTotalQuantity) {
    const TwapStrategy strategy{3600.0, 37};
    const ParentOrder parent{1, Side::Buy, 1234567};

    const auto schedule = strategy.generateSchedule(parent);

    const Quantity total = std::accumulate(
        schedule.begin(),
        schedule.end(),
        Quantity{0},
        [](Quantity sum, const ScheduledOrder& child) {
            return sum + child.quantity;
        }
    );

    EXPECT_EQ(total, parent.quantity);
}

TEST(TwapStrategyTest, GeneratesCorrectSubmissionTimes) {
    const TwapStrategy strategy{1800.0, 6};
    const ParentOrder parent{1, Side::Buy, 10000};

    const auto schedule = strategy.generateSchedule(parent);

    ASSERT_EQ(schedule.size(), 6u);

    EXPECT_DOUBLE_EQ(schedule[0].scheduledTime, 0.0);
    EXPECT_DOUBLE_EQ(schedule[1].scheduledTime, 300.0);
    EXPECT_DOUBLE_EQ(schedule[2].scheduledTime, 600.0);
    EXPECT_DOUBLE_EQ(schedule[3].scheduledTime, 900.0);
    EXPECT_DOUBLE_EQ(schedule[4].scheduledTime, 1200.0);
    EXPECT_DOUBLE_EQ(schedule[5].scheduledTime, 1500.0);
}

TEST(TwapStrategyTest, PreservesParentInformation) {
    const TwapStrategy strategy{120.0, 4};
    const ParentOrder parent{9876, Side::Sell, 100};

    const auto schedule = strategy.generateSchedule(parent);

    ASSERT_EQ(schedule.size(), 4u);

    for (std::size_t i = 0; i < schedule.size(); ++i) {
        EXPECT_EQ(schedule[i].parentId, parent.id);
        EXPECT_EQ(schedule[i].side, Side::Sell);
        EXPECT_EQ(schedule[i].sliceIndex, i);
        EXPECT_TRUE(schedule[i].isValid());
    }
}

TEST(TwapStrategyTest, SingleSliceUsesEntireQuantity) {
    const TwapStrategy strategy{60.0, 1};
    const ParentOrder parent{1, Side::Buy, 5000};

    const auto schedule = strategy.generateSchedule(parent);

    ASSERT_EQ(schedule.size(), 1u);

    EXPECT_EQ(schedule[0].quantity, 5000);
    EXPECT_DOUBLE_EQ(schedule[0].scheduledTime, 0.0);
}

TEST(TwapStrategyTest, OneSharePerSlice) {
    const TwapStrategy strategy{100.0, 100};
    const ParentOrder parent{1, Side::Sell, 100};

    const auto schedule = strategy.generateSchedule(parent);

    ASSERT_EQ(schedule.size(), 100u);

    for (const auto& child : schedule) {
        EXPECT_EQ(child.quantity, 1);
    }
}

TEST(TwapStrategyTest, HandlesFractionalIntervals) {
    const TwapStrategy strategy{10.0, 3};
    const ParentOrder parent{1, Side::Buy, 100};

    const auto schedule = strategy.generateSchedule(parent);

    ASSERT_EQ(schedule.size(), 3u);

    EXPECT_NEAR(schedule[0].scheduledTime, 0.0, 1e-12);
    EXPECT_NEAR(schedule[1].scheduledTime, 10.0 / 3.0, 1e-12);
    EXPECT_NEAR(schedule[2].scheduledTime, 20.0 / 3.0, 1e-12);
}

TEST(TwapStrategyTest, HandlesMaximumParentQuantity) {
    const TwapStrategy strategy{1800.0, 7};

    const ParentOrder parent{
        1,
        Side::Buy,
        std::numeric_limits<Quantity>::max()
    };

    const auto schedule = strategy.generateSchedule(parent);

    ASSERT_EQ(schedule.size(), 7u);

    Quantity total{};

    for (const auto& child : schedule) {
        ASSERT_GT(child.quantity, 0);
        total += child.quantity;
    }

    EXPECT_EQ(total, parent.quantity);
}

} // namespace
} // namespace riskbook