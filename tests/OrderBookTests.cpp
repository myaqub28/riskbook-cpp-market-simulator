#include "riskbook/OrderBook.hpp"

#include <gtest/gtest.h>
#include <optional>
#include <stdexcept>

namespace riskbook {
namespace {

TEST(OrderBookTest, StartsEmpty) {
    const OrderBook book;

    EXPECT_TRUE(book.empty());
}

TEST(OrderBookTest, StartsWithNoPriceLevels) {
    const OrderBook book;

    EXPECT_EQ(book.bidLevelCount(), 0u);
    EXPECT_EQ(book.askLevelCount(), 0u);
}

TEST(OrderBookTest, StartsWithoutBestPrices) {
    const OrderBook book;

    EXPECT_FALSE(book.bestBid().has_value());
    EXPECT_FALSE(book.bestAsk().has_value());
}

TEST(OrderBookTest, AddsBuyLimitOrder) {
    OrderBook book;

    book.addLimitOrder(Order{1, Side::Buy, 100, 10000});

    EXPECT_FALSE(book.empty());
    EXPECT_EQ(book.bidLevelCount(), 1u);
    EXPECT_EQ(book.askLevelCount(), 0u);
    EXPECT_EQ(book.bestBid(), 10000);
    EXPECT_EQ(book.bidQuantityAt(10000), 100);
}

TEST(OrderBookTest, AddsSellLimitOrder) {
    OrderBook book;

    book.addLimitOrder(Order{1, Side::Sell, 75, 10002});

    EXPECT_FALSE(book.empty());
    EXPECT_EQ(book.bidLevelCount(), 0u);
    EXPECT_EQ(book.askLevelCount(), 1u);
    EXPECT_EQ(book.bestAsk(), 10002);
    EXPECT_EQ(book.askQuantityAt(10002), 75);
}

TEST(OrderBookTest, SelectsHighestBid) {
    OrderBook book;

    book.addLimitOrder(Order{1, Side::Buy, 100, 9998});
    book.addLimitOrder(Order{2, Side::Buy, 150, 10000});
    book.addLimitOrder(Order{3, Side::Buy, 200, 9999});

    EXPECT_EQ(book.bestBid(), 10000);
    EXPECT_EQ(book.bidLevelCount(), 3u);
}

TEST(OrderBookTest, SelectsLowestAsk) {
    OrderBook book;

    book.addLimitOrder(Order{1, Side::Sell, 100, 10004});
    book.addLimitOrder(Order{2, Side::Sell, 150, 10002});
    book.addLimitOrder(Order{3, Side::Sell, 200, 10003});

    EXPECT_EQ(book.bestAsk(), 10002);
    EXPECT_EQ(book.askLevelCount(), 3u);
}

TEST(OrderBookTest, AggregatesBidsAtSamePrice) {
    OrderBook book;

    book.addLimitOrder(Order{1, Side::Buy, 100, 10000});
    book.addLimitOrder(Order{2, Side::Buy, 50, 10000});
    book.addLimitOrder(Order{3, Side::Buy, 75, 10000});

    EXPECT_EQ(book.bidLevelCount(), 1u);
    EXPECT_EQ(book.bidQuantityAt(10000), 225);
}

TEST(OrderBookTest, AggregatesAsksAtSamePrice) {
    OrderBook book;

    book.addLimitOrder(Order{1, Side::Sell, 100, 10002});
    book.addLimitOrder(Order{2, Side::Sell, 150, 10002});

    EXPECT_EQ(book.askLevelCount(), 1u);
    EXPECT_EQ(book.askQuantityAt(10002), 250);
}

TEST(OrderBookTest, CalculatesSpread) {
    OrderBook book;

    book.addLimitOrder(Order{1, Side::Buy, 100, 10000});
    book.addLimitOrder(Order{2, Side::Sell, 75, 10002});

    EXPECT_EQ(book.bestBid(), 10000);
    EXPECT_EQ(book.bestAsk(), 10002);
    EXPECT_EQ(book.spread(), 2);
}

TEST(OrderBookTest, HasNoSpreadWhenEmpty) {
    const OrderBook book;

    EXPECT_FALSE(book.spread().has_value());
}

TEST(OrderBookTest, HasNoSpreadWithOnlyBids) {
    OrderBook book;

    book.addLimitOrder(Order{1, Side::Buy, 100, 10000});

    EXPECT_FALSE(book.spread().has_value());
    EXPECT_FALSE(book.bestAsk().has_value());
}

TEST(OrderBookTest, HasNoSpreadWithOnlyAsks) {
    OrderBook book;

    book.addLimitOrder(Order{1, Side::Sell, 100, 10002});

    EXPECT_FALSE(book.spread().has_value());
    EXPECT_FALSE(book.bestBid().has_value());
}

TEST(OrderBookTest, ReturnsZeroForMissingPriceLevels) {
    OrderBook book;

    book.addLimitOrder(Order{1, Side::Buy, 100, 10000});
    book.addLimitOrder(Order{2, Side::Sell, 100, 10002});

    EXPECT_EQ(book.bidQuantityAt(9999), 0);
    EXPECT_EQ(book.askQuantityAt(10003), 0);

    EXPECT_EQ(book.bidLevelCount(), 1u);
    EXPECT_EQ(book.askLevelCount(), 1u);
}

TEST(OrderBookTest, RejectsInvalidOrder) {
    OrderBook book;

    const Order order{1, Side::Buy, 0, 10000};

    EXPECT_THROW(book.addLimitOrder(order), std::invalid_argument);

    EXPECT_TRUE(book.empty());
}

TEST(OrderBookTest, RejectsMarketOrder) {
    OrderBook book;

    const Order order{1, Side::Buy, 100, std::nullopt};

    EXPECT_THROW(book.addLimitOrder(order), std::invalid_argument);

    EXPECT_TRUE(book.empty());
}

TEST(OrderBookTest, RejectsCrossingBuyOrder) {
    OrderBook book;

    book.addLimitOrder(Order{1, Side::Sell, 100, 10002});

    const Order equalPrice{2, Side::Buy, 50, 10002};
    const Order higherPrice{3, Side::Buy, 50, 10003};

    EXPECT_THROW(book.addLimitOrder(equalPrice), std::invalid_argument);
    EXPECT_THROW(book.addLimitOrder(higherPrice), std::invalid_argument);

    EXPECT_EQ(book.askQuantityAt(10002), 100);
    EXPECT_EQ(book.bidLevelCount(), 0u);
}

TEST(OrderBookTest, RejectsCrossingSellOrder) {
    OrderBook book;

    book.addLimitOrder(Order{1, Side::Buy, 100, 10000});

    const Order equalPrice{2, Side::Sell, 50, 10000};
    const Order lowerPrice{3, Side::Sell, 50, 9999};

    EXPECT_THROW(book.addLimitOrder(equalPrice), std::invalid_argument);
    EXPECT_THROW(book.addLimitOrder(lowerPrice), std::invalid_argument);

    EXPECT_EQ(book.bidQuantityAt(10000), 100);
    EXPECT_EQ(book.askLevelCount(), 0u);
}
} // namespace
} // namespace riskbook