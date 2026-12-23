#include "riskbook/PriceLevel.hpp"

#include <gtest/gtest.h>

#include <limits>
#include <optional>
#include <stdexcept>

namespace riskbook {
namespace {

TEST(PriceLevelTest, StartsEmpty) {
    const PriceLevel level{10000, Side::Buy};

    EXPECT_EQ(level.price(), 10000);
    EXPECT_EQ(level.side(), Side::Buy);
    EXPECT_EQ(level.totalQuantity(), 0);
    EXPECT_EQ(level.orderCount(), 0u);
    EXPECT_TRUE(level.empty());
}

TEST(PriceLevelTest, RejectsZeroPrice) {
    EXPECT_THROW(
        (PriceLevel{0, Side::Buy}),
        std::invalid_argument
    );
}

TEST(PriceLevelTest, RejectsNegativePrice) {
    EXPECT_THROW(
        (PriceLevel{-100, Side::Sell}),
        std::invalid_argument
    );
}

TEST(PriceLevelTest, AddsSingleOrder) {
    PriceLevel level{10000, Side::Buy};

    const Order order{1, Side::Buy, 100, 10000};

    level.addOrder(order);

    EXPECT_FALSE(level.empty());
    EXPECT_EQ(level.orderCount(), 1u);
    EXPECT_EQ(level.totalQuantity(), 100);
    EXPECT_EQ(level.front().id, 1u);
}

TEST(PriceLevelTest, AccumulatesQuantityAcrossOrders) {
    PriceLevel level{10000, Side::Buy};

    level.addOrder(Order{1, Side::Buy, 100, 10000});
    level.addOrder(Order{2, Side::Buy, 50, 10000});
    level.addOrder(Order{3, Side::Buy, 75, 10000});

    EXPECT_EQ(level.orderCount(), 3u);
    EXPECT_EQ(level.totalQuantity(), 225);
}

TEST(PriceLevelTest, PreservesFifoPriority) {
    PriceLevel level{10000, Side::Buy};

    level.addOrder(Order{50, Side::Buy, 100, 10000});
    level.addOrder(Order{10, Side::Buy, 50, 10000});
    level.addOrder(Order{30, Side::Buy, 75, 10000});

    EXPECT_EQ(level.front().id, 50u);

    level.removeFront();
    EXPECT_EQ(level.front().id, 10u);

    level.removeFront();
    EXPECT_EQ(level.front().id, 30u);
}

TEST(PriceLevelTest, UpdatesQuantityAfterRemoval) {
    PriceLevel level{10000, Side::Sell};

    level.addOrder(Order{1, Side::Sell, 100, 10000});
    level.addOrder(Order{2, Side::Sell, 50, 10000});

    level.removeFront();

    EXPECT_EQ(level.orderCount(), 1u);
    EXPECT_EQ(level.totalQuantity(), 50);
    EXPECT_EQ(level.front().id, 2u);
}

TEST(PriceLevelTest, BecomesEmptyAfterFinalRemoval) {
    PriceLevel level{10000, Side::Buy};

    level.addOrder(Order{1, Side::Buy, 100, 10000});

    level.removeFront();

    EXPECT_TRUE(level.empty());
    EXPECT_EQ(level.orderCount(), 0u);
    EXPECT_EQ(level.totalQuantity(), 0);
}

TEST(PriceLevelTest, RejectsAccessToEmptyLevel) {
    const PriceLevel level{10000, Side::Buy};

    EXPECT_THROW(
        static_cast<void>(level.front()),
        std::out_of_range
    );
}

TEST(PriceLevelTest, RejectsRemovalFromEmptyLevel) {
    PriceLevel level{10000, Side::Buy};

    EXPECT_THROW(level.removeFront(), std::out_of_range);
}

TEST(PriceLevelTest, RejectsInvalidOrder) {
    PriceLevel level{10000, Side::Buy};

    const Order order{1, Side::Buy, 0, 10000};

    EXPECT_THROW(level.addOrder(order), std::invalid_argument);

    EXPECT_TRUE(level.empty());
    EXPECT_EQ(level.totalQuantity(), 0);
}

TEST(PriceLevelTest, RejectsMarketOrder) {
    PriceLevel level{10000, Side::Buy};

    const Order order{1, Side::Buy, 100, std::nullopt};

    EXPECT_THROW(level.addOrder(order), std::invalid_argument);

    EXPECT_TRUE(level.empty());
    EXPECT_EQ(level.totalQuantity(), 0);
}

TEST(PriceLevelTest, RejectsMismatchedPrice) {
    PriceLevel level{10000, Side::Buy};

    const Order order{1, Side::Buy, 100, 9999};

    EXPECT_THROW(level.addOrder(order), std::invalid_argument);

    EXPECT_TRUE(level.empty());
    EXPECT_EQ(level.totalQuantity(), 0);
}

TEST(PriceLevelTest, RejectsMismatchedSide) {
    PriceLevel level{10000, Side::Buy};

    const Order order{1, Side::Sell, 100, 10000};

    EXPECT_THROW(level.addOrder(order), std::invalid_argument);

    EXPECT_TRUE(level.empty());
    EXPECT_EQ(level.totalQuantity(), 0);
}

TEST(PriceLevelTest, RejectsQuantityOverflow) {
    PriceLevel level{10000, Side::Buy};

    const Quantity maximum =
        std::numeric_limits<Quantity>::max();

    level.addOrder(Order{1, Side::Buy, maximum, 10000});

    const Order additional{2, Side::Buy, 1, 10000};

    EXPECT_THROW(
        level.addOrder(additional),
        std::overflow_error
    );

    EXPECT_EQ(level.orderCount(), 1u);
    EXPECT_EQ(level.totalQuantity(), maximum);
    EXPECT_EQ(level.front().id, 1u);
}

} // namespace
} // namespace riskbook