#include "riskbook/ExecutionResult.hpp"

#include <gtest/gtest.h>

#include <optional>
#include <stdexcept>

namespace riskbook {
namespace {
TEST(ExecutionResultTest, StartsWithUnfilledMarketOrder) {
    const Order order{9, Side::Buy, 400, std::nullopt};

    const ExecutionResult result{order};

    EXPECT_TRUE(result.trades().empty());
    EXPECT_EQ(result.executedQuantity(), 0);
    EXPECT_EQ(result.remainingQuantity(), 400);
    EXPECT_EQ(result.restingQuantity(), 0);
    EXPECT_EQ(result.canceledQuantity(), 400);
    EXPECT_FALSE(result.fullyFilled());
}

TEST(ExecutionResultTest, UnfilledLimitOrderCanRest) {
    const Order order{9, Side::Buy, 400, 10005};

    const ExecutionResult result{order};

    EXPECT_EQ(result.executedQuantity(), 0);
    EXPECT_EQ(result.remainingQuantity(), 400);
    EXPECT_EQ(result.restingQuantity(), 400);
    EXPECT_EQ(result.canceledQuantity(), 0);
    EXPECT_FALSE(result.fullyFilled());
}

TEST(ExecutionResultTest, RecordsSingleTrade) {
    const Order order{9, Side::Buy, 400, std::nullopt};
    ExecutionResult result{order};

    const Trade trade{5, 9, 10002, 100, Side::Buy};

    result.recordTrade(trade);

    ASSERT_EQ(result.trades().size(), 1u);
    EXPECT_EQ(result.trades().front(), trade);

    EXPECT_EQ(result.executedQuantity(), 100);
    EXPECT_EQ(result.remainingQuantity(), 300);
    EXPECT_EQ(result.canceledQuantity(), 300);
    EXPECT_FALSE(result.fullyFilled());
}

TEST(ExecutionResultTest, RecordsMultipleTrades) {
    const Order order{9, Side::Buy, 400, std::nullopt};
    ExecutionResult result{order};

    result.recordTrade(Trade{5, 9, 10002, 100, Side::Buy});
    result.recordTrade(Trade{7, 9, 10002, 50, Side::Buy});
    result.recordTrade(Trade{6, 9, 10003, 150, Side::Buy});
    result.recordTrade(Trade{8, 9, 10004, 100, Side::Buy});

    ASSERT_EQ(result.trades().size(), 4u);

    EXPECT_EQ(result.trades()[0].makerOrderId, 5u);
    EXPECT_EQ(result.trades()[1].makerOrderId, 7u);
    EXPECT_EQ(result.trades()[2].makerOrderId, 6u);
    EXPECT_EQ(result.trades()[3].makerOrderId, 8u);

    EXPECT_EQ(result.executedQuantity(), 400);
    EXPECT_EQ(result.remainingQuantity(), 0);
    EXPECT_EQ(result.restingQuantity(), 0);
    EXPECT_EQ(result.canceledQuantity(), 0);
    EXPECT_TRUE(result.fullyFilled());
}

TEST(ExecutionResultTest, TracksRemainingLimitQuantity) {
    const Order order{9, Side::Buy, 400, 10005};
    ExecutionResult result{order};

    result.recordTrade(Trade{5, 9, 10002, 100, Side::Buy});

    EXPECT_EQ(result.executedQuantity(), 100);
    EXPECT_EQ(result.remainingQuantity(), 300);
    EXPECT_EQ(result.restingQuantity(), 300);
    EXPECT_EQ(result.canceledQuantity(), 0);
    EXPECT_FALSE(result.fullyFilled());

    EXPECT_EQ(
        result.executedQuantity() +
        result.restingQuantity() +
        result.canceledQuantity(),
        order.quantity
    );
}

TEST(ExecutionResultTest, RejectsInvalidIncomingOrder) {
    const Order order{9, Side::Buy, 0, 10005};

    EXPECT_THROW(
        (ExecutionResult{order}),
        std::invalid_argument
    );
}

explicit ExecutionResult(const Order& order)
    : order_(order) {
    if (!order_.isValid()) {
        throw std::invalid_argument("Invalid incoming order");
    }
}

TEST(ExecutionResultTest, RejectsZeroMakerId) {
    const Order order{9, Side::Buy, 100, std::nullopt};
    ExecutionResult result{order};

    const Trade trade{0, 9, 10002, 50, Side::Buy};

    EXPECT_THROW(result.recordTrade(trade), std::invalid_argument);

    EXPECT_TRUE(result.trades().empty());
    EXPECT_EQ(result.executedQuantity(), 0);
}

TEST(ExecutionResultTest, RejectsIncorrectTakerId) {
    const Order order{9, Side::Buy, 100, std::nullopt};
    ExecutionResult result{order};

    const Trade trade{5, 10, 10002, 50, Side::Buy};

    EXPECT_THROW(result.recordTrade(trade), std::invalid_argument);

    EXPECT_TRUE(result.trades().empty());
    EXPECT_EQ(result.executedQuantity(), 0);
}

TEST(ExecutionResultTest, RejectsIdenticalOrderIds) {
    const Order order{9, Side::Buy, 100, std::nullopt};
    ExecutionResult result{order};

    const Trade trade{9, 9, 10002, 50, Side::Buy};

    EXPECT_THROW(result.recordTrade(trade), std::invalid_argument);

    EXPECT_TRUE(result.trades().empty());
    EXPECT_EQ(result.executedQuantity(), 0);
}

TEST(ExecutionResultTest, RejectsIncorrectTakerSide) {
    const Order order{9, Side::Buy, 100, std::nullopt};
    ExecutionResult result{order};

    const Trade trade{5, 9, 10002, 50, Side::Sell};

    EXPECT_THROW(result.recordTrade(trade), std::invalid_argument);

    EXPECT_TRUE(result.trades().empty());
    EXPECT_EQ(result.executedQuantity(), 0);
}

TEST(ExecutionResultTest, RejectsZeroTradePrice) {
    const Order order{9, Side::Buy, 100, std::nullopt};
    ExecutionResult result{order};

    const Trade trade{5, 9, 0, 50, Side::Buy};

    EXPECT_THROW(result.recordTrade(trade), std::invalid_argument);

    EXPECT_TRUE(result.trades().empty());
}

TEST(ExecutionResultTest, RejectsNegativeTradePrice) {
    const Order order{9, Side::Sell, 100, std::nullopt};
    ExecutionResult result{order};

    const Trade trade{5, 9, -10002, 50, Side::Sell};

    EXPECT_THROW(result.recordTrade(trade), std::invalid_argument);

    EXPECT_TRUE(result.trades().empty());
}

TEST(ExecutionResultTest, RejectsZeroTradeQuantity) {
    const Order order{9, Side::Buy, 100, std::nullopt};
    ExecutionResult result{order};

    const Trade trade{5, 9, 10002, 0, Side::Buy};

    EXPECT_THROW(result.recordTrade(trade), std::invalid_argument);

    EXPECT_EQ(result.remainingQuantity(), 100);
}

TEST(ExecutionResultTest, RejectsNegativeTradeQuantity) {
    const Order order{9, Side::Sell, 100, std::nullopt};
    ExecutionResult result{order};

    const Trade trade{5, 9, 10002, -50, Side::Sell};

    EXPECT_THROW(result.recordTrade(trade), std::invalid_argument);

    EXPECT_EQ(result.remainingQuantity(), 100);
}

TEST(ExecutionResultTest, RejectsTradeExceedingOrderQuantity) {
    const Order order{9, Side::Buy, 100, std::nullopt};
    ExecutionResult result{order};

    const Trade trade{5, 9, 10002, 101, Side::Buy};

    EXPECT_THROW(result.recordTrade(trade), std::invalid_argument);

    EXPECT_EQ(result.executedQuantity(), 0);
    EXPECT_EQ(result.remainingQuantity(), 100);
    EXPECT_TRUE(result.trades().empty());
}

TEST(ExecutionResultTest, RejectsCumulativeOverfill) {
    const Order order{9, Side::Buy, 100, std::nullopt};
    ExecutionResult result{order};

    result.recordTrade(Trade{5, 9, 10002, 60, Side::Buy});

    const Trade excessiveTrade{7, 9, 10002, 41, Side::Buy};

    EXPECT_THROW(
        result.recordTrade(excessiveTrade),
        std::invalid_argument
    );

    EXPECT_EQ(result.executedQuantity(), 60);
    EXPECT_EQ(result.remainingQuantity(), 40);
    ASSERT_EQ(result.trades().size(), 1u);
    EXPECT_EQ(result.trades().front().makerOrderId, 5u);
}

TEST(ExecutionResultTest, RejectsBuyAboveLimitPrice) {
    const Order order{9, Side::Buy, 100, 10005};
    ExecutionResult result{order};

    const Trade trade{5, 9, 10006, 50, Side::Buy};

    EXPECT_THROW(result.recordTrade(trade), std::invalid_argument);

    EXPECT_EQ(result.executedQuantity(), 0);
    EXPECT_EQ(result.restingQuantity(), 100);
}

TEST(ExecutionResultTest, RejectsSellBelowLimitPrice) {
    const Order order{9, Side::Sell, 100, 10005};
    ExecutionResult result{order};

    const Trade trade{5, 9, 10004, 50, Side::Sell};

    EXPECT_THROW(result.recordTrade(trade), std::invalid_argument);

    EXPECT_EQ(result.executedQuantity(), 0);
    EXPECT_EQ(result.restingQuantity(), 100);
}

TEST(ExecutionResultTest, AcceptsExecutionAtLimitPrice) {
    const Order order{9, Side::Buy, 100, 10005};
    ExecutionResult result{order};

    result.recordTrade(Trade{5, 9, 10005, 100, Side::Buy});

    EXPECT_TRUE(result.fullyFilled());
    EXPECT_EQ(result.executedQuantity(), 100);
    EXPECT_EQ(result.remainingQuantity(), 0);
    EXPECT_EQ(result.restingQuantity(), 0);
}

TEST(ExecutionResultTest, RecordsSellSideExecution) {
    const Order order{9, Side::Sell, 200, 10000};
    ExecutionResult result{order};

    result.recordTrade(Trade{1, 9, 10002, 75, Side::Sell});
    result.recordTrade(Trade{2, 9, 10000, 50, Side::Sell});

    ASSERT_EQ(result.trades().size(), 2u);

    EXPECT_EQ(result.executedQuantity(), 125);
    EXPECT_EQ(result.remainingQuantity(), 75);
    EXPECT_EQ(result.restingQuantity(), 75);
    EXPECT_EQ(result.canceledQuantity(), 0);

    EXPECT_EQ(
        result.executedQuantity() +
        result.restingQuantity() +
        result.canceledQuantity(),
        order.quantity
    );
}

} // namespace
} // namespace riskbook