#include "riskbook/Order.hpp"

#include <gtest/gtest.h>

#include <optional>

namespace riskbook {
namespace {

TEST(OrderTest, AcceptsValidBuyLimitOrder) {
    const Order order{1, Side::Buy, 100, 15025};

    EXPECT_TRUE(order.isValid());
}

TEST(OrderTest, AcceptsValidSellLimitOrder) {
    const Order order{2, Side::Sell, 100, 15025};

    EXPECT_TRUE(order.isValid());
}

TEST(OrderTest, AcceptsValidBuyMarketOrder) {
    const Order order{3, Side::Buy, 100, std::nullopt};

    EXPECT_TRUE(order.isValid());
}

TEST(OrderTest, AcceptsValidSellMarketOrder) {
    const Order order{4, Side::Sell, 100, std::nullopt};

    EXPECT_TRUE(order.isValid());
}

TEST(OrderTest, RejectsZeroOrderId) {
    const Order order{0, Side::Buy, 100, 15025};

    EXPECT_FALSE(order.isValid());
}

TEST(OrderTest, RejectsZeroQuantity) {
    const Order order{5, Side::Buy, 0, 15025};

    EXPECT_FALSE(order.isValid());
}

TEST(OrderTest, RejectsNegativeQuantity) {
    const Order order{6, Side::Sell, -100, 15025};

    EXPECT_FALSE(order.isValid());
}

TEST(OrderTest, RejectsZeroLimitPrice) {
    const Order order{7, Side::Buy, 100, 0};

    EXPECT_FALSE(order.isValid());
}

TEST(OrderTest, RejectsNegativeLimitPrice) {
    const Order order{8, Side::Sell, 100, -15025};

    EXPECT_FALSE(order.isValid());
}

TEST(OrderTest, AcceptsMinimumPositiveValues) {
    const Order order{1, Side::Buy, 1, 1};

    EXPECT_TRUE(order.isValid());
}

TEST(OrderTest, RejectsDefaultConstructedOrder) {
    const Order order{};

    EXPECT_FALSE(order.isValid());
}

} // namespace
} // namespace riskbook