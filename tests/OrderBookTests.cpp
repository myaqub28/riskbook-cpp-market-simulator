#include "riskbook/OrderBook.hpp"

#include <gtest/gtest.h>
#include <optional>
#include <stdexcept>
#include <type_traits>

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

TEST(OrderBookTest, MarketBuyExecutesAgainstRestingSell) {
    OrderBook book;

    book.addLimitOrder(Order{5, Side::Sell, 100, 10002});

    const auto result = book.submitOrder(
        Order{9, Side::Buy, 60, std::nullopt}
    );

    ASSERT_EQ(result.trades().size(), 1u);

    EXPECT_EQ(result.executedQuantity(), 60);
    EXPECT_EQ(result.remainingQuantity(), 0);
    EXPECT_TRUE(result.fullyFilled());

    EXPECT_EQ(result.trades().front().makerOrderId, 5u);
    EXPECT_EQ(result.trades().front().takerOrderId, 9u);
    EXPECT_EQ(result.trades().front().price, 10002);
    EXPECT_EQ(result.trades().front().quantity, 60);
    EXPECT_EQ(result.trades().front().takerSide, Side::Buy);

    EXPECT_EQ(book.askQuantityAt(10002), 40);
}

TEST(OrderBookTest, MarketSellExecutesAgainstRestingBuy) {
    OrderBook book;

    book.addLimitOrder(Order{1, Side::Buy, 100, 10000});

    const auto result = book.submitOrder(
        Order{9, Side::Sell, 75, std::nullopt}
    );

    ASSERT_EQ(result.trades().size(), 1u);

    EXPECT_EQ(result.executedQuantity(), 75);
    EXPECT_TRUE(result.fullyFilled());

    EXPECT_EQ(result.trades().front().makerOrderId, 1u);
    EXPECT_EQ(result.trades().front().price, 10000);
    EXPECT_EQ(result.trades().front().takerSide, Side::Sell);

    EXPECT_EQ(book.bidQuantityAt(10000), 25);
}

TEST(OrderBookTest, RemovesExhaustedPriceLevel) {
    OrderBook book;

    book.addLimitOrder(Order{5, Side::Sell, 100, 10002});

    const auto result = book.submitOrder(
        Order{9, Side::Buy, 100, std::nullopt}
    );

    EXPECT_TRUE(result.fullyFilled());
    EXPECT_EQ(result.executedQuantity(), 100);

    EXPECT_TRUE(book.empty());
    EXPECT_EQ(book.askLevelCount(), 0u);
    EXPECT_FALSE(book.bestAsk().has_value());
}

TEST(OrderBookTest, MarketBuySweepsMultiplePriceLevels) {
    OrderBook book;

    book.addLimitOrder(Order{5, Side::Sell, 100, 10002});
    book.addLimitOrder(Order{7, Side::Sell, 50, 10002});
    book.addLimitOrder(Order{6, Side::Sell, 150, 10003});
    book.addLimitOrder(Order{8, Side::Sell, 300, 10004});

    const auto result = book.submitOrder(
        Order{9, Side::Buy, 400, std::nullopt}
    );

    ASSERT_EQ(result.trades().size(), 4u);

    EXPECT_EQ(result.trades()[0].makerOrderId, 5u);
    EXPECT_EQ(result.trades()[1].makerOrderId, 7u);
    EXPECT_EQ(result.trades()[2].makerOrderId, 6u);
    EXPECT_EQ(result.trades()[3].makerOrderId, 8u);

    EXPECT_EQ(result.trades()[0].quantity, 100);
    EXPECT_EQ(result.trades()[1].quantity, 50);
    EXPECT_EQ(result.trades()[2].quantity, 150);
    EXPECT_EQ(result.trades()[3].quantity, 100);

    EXPECT_EQ(result.executedQuantity(), 400);
    EXPECT_TRUE(result.fullyFilled());

    EXPECT_EQ(book.askLevelCount(), 1u);
    EXPECT_EQ(book.bestAsk(), 10004);
    EXPECT_EQ(book.askQuantityAt(10004), 200);
}

TEST(OrderBookTest, CancelsUnfilledMarketQuantity) {
    OrderBook book;

    book.addLimitOrder(Order{5, Side::Sell, 100, 10002});

    const auto result = book.submitOrder(
        Order{9, Side::Buy, 250, std::nullopt}
    );

    EXPECT_EQ(result.executedQuantity(), 100);
    EXPECT_EQ(result.remainingQuantity(), 150);
    EXPECT_EQ(result.canceledQuantity(), 150);
    EXPECT_EQ(result.restingQuantity(), 0);

    EXPECT_FALSE(result.fullyFilled());
    EXPECT_TRUE(book.empty());
}

TEST(OrderBookTest, RestsUnfilledLimitQuantity) {
    OrderBook book;

    book.addLimitOrder(Order{5, Side::Sell, 100, 10002});
    book.addLimitOrder(Order{6, Side::Sell, 150, 10004});

    const auto result = book.submitOrder(
        Order{9, Side::Buy, 250, 10003}
    );

    EXPECT_EQ(result.executedQuantity(), 100);
    EXPECT_EQ(result.restingQuantity(), 150);
    EXPECT_EQ(result.canceledQuantity(), 0);

    EXPECT_EQ(book.bestBid(), 10003);
    EXPECT_EQ(book.bidQuantityAt(10003), 150);

    EXPECT_EQ(book.bestAsk(), 10004);
    EXPECT_EQ(book.askQuantityAt(10004), 150);

    EXPECT_EQ(book.spread(), 1);
}

TEST(OrderBookTest, MarketBuyAgainstEmptyBook) {
    OrderBook book;

    const auto result = book.submitOrder(
        Order{1, Side::Buy, 100, std::nullopt}
    );

    EXPECT_TRUE(result.trades().empty());
    EXPECT_EQ(result.executedQuantity(), 0);
    EXPECT_EQ(result.canceledQuantity(), 100);
    EXPECT_EQ(result.restingQuantity(), 0);
    EXPECT_FALSE(result.fullyFilled());

    EXPECT_TRUE(book.empty());
}

TEST(OrderBookTest, MarketSellAgainstEmptyBook) {
    OrderBook book;

    const auto result = book.submitOrder(
        Order{1, Side::Sell, 100, std::nullopt}
    );

    EXPECT_TRUE(result.trades().empty());
    EXPECT_EQ(result.executedQuantity(), 0);
    EXPECT_EQ(result.canceledQuantity(), 100);
    EXPECT_EQ(result.restingQuantity(), 0);

    EXPECT_TRUE(book.empty());
}

TEST(OrderBookTest, NonCrossingBuyLimitRests) {
    OrderBook book;

    book.addLimitOrder(Order{5, Side::Sell, 100, 10005});

    const auto result = book.submitOrder(
        Order{9, Side::Buy, 150, 10000}
    );

    EXPECT_TRUE(result.trades().empty());
    EXPECT_EQ(result.executedQuantity(), 0);
    EXPECT_EQ(result.restingQuantity(), 150);
    EXPECT_EQ(result.canceledQuantity(), 0);

    EXPECT_EQ(book.bestBid(), 10000);
    EXPECT_EQ(book.bestAsk(), 10005);
    EXPECT_EQ(book.bidQuantityAt(10000), 150);
    EXPECT_EQ(book.spread(), 5);
}

TEST(OrderBookTest, NonCrossingSellLimitRests) {
    OrderBook book;

    book.addLimitOrder(Order{1, Side::Buy, 100, 10000});

    const auto result = book.submitOrder(
        Order{9, Side::Sell, 150, 10005}
    );

    EXPECT_TRUE(result.trades().empty());
    EXPECT_EQ(result.executedQuantity(), 0);
    EXPECT_EQ(result.restingQuantity(), 150);
    EXPECT_EQ(result.canceledQuantity(), 0);

    EXPECT_EQ(book.bestBid(), 10000);
    EXPECT_EQ(book.bestAsk(), 10005);
    EXPECT_EQ(book.askQuantityAt(10005), 150);
    EXPECT_EQ(book.spread(), 5);
}

TEST(OrderBookTest, ExecutesAtEqualLimitPrice) {
    OrderBook book;

    book.addLimitOrder(Order{5, Side::Sell, 100, 10002});

    const auto result = book.submitOrder(
        Order{9, Side::Buy, 100, 10002}
    );

    ASSERT_EQ(result.trades().size(), 1u);

    EXPECT_EQ(result.trades().front().price, 10002);
    EXPECT_EQ(result.executedQuantity(), 100);
    EXPECT_TRUE(result.fullyFilled());
    EXPECT_TRUE(book.empty());
}

TEST(OrderBookTest, BuyLimitReceivesPriceImprovement) {
    OrderBook book;

    book.addLimitOrder(Order{5, Side::Sell, 100, 10002});

    const auto result = book.submitOrder(
        Order{9, Side::Buy, 100, 10010}
    );

    ASSERT_EQ(result.trades().size(), 1u);

    EXPECT_EQ(result.trades().front().price, 10002);
    EXPECT_EQ(result.executedQuantity(), 100);
    EXPECT_TRUE(result.fullyFilled());
}

TEST(OrderBookTest, SellLimitReceivesPriceImprovement) {
    OrderBook book;

    book.addLimitOrder(Order{1, Side::Buy, 100, 10010});

    const auto result = book.submitOrder(
        Order{9, Side::Sell, 100, 10002}
    );

    ASSERT_EQ(result.trades().size(), 1u);

    EXPECT_EQ(result.trades().front().price, 10010);
    EXPECT_EQ(result.executedQuantity(), 100);
    EXPECT_TRUE(result.fullyFilled());
}

TEST(OrderBookTest, MarketSellSweepsMultiplePriceLevels) {
    OrderBook book;

    book.addLimitOrder(Order{1, Side::Buy, 100, 10000});
    book.addLimitOrder(Order{2, Side::Buy, 50, 10000});
    book.addLimitOrder(Order{3, Side::Buy, 200, 9999});
    book.addLimitOrder(Order{4, Side::Buy, 75, 9998});

    const auto result = book.submitOrder(
        Order{9, Side::Sell, 400, std::nullopt}
    );

    ASSERT_EQ(result.trades().size(), 4u);

    EXPECT_EQ(result.trades()[0].makerOrderId, 1u);
    EXPECT_EQ(result.trades()[1].makerOrderId, 2u);
    EXPECT_EQ(result.trades()[2].makerOrderId, 3u);
    EXPECT_EQ(result.trades()[3].makerOrderId, 4u);

    EXPECT_EQ(result.trades()[0].price, 10000);
    EXPECT_EQ(result.trades()[1].price, 10000);
    EXPECT_EQ(result.trades()[2].price, 9999);
    EXPECT_EQ(result.trades()[3].price, 9998);

    EXPECT_EQ(result.trades()[0].quantity, 100);
    EXPECT_EQ(result.trades()[1].quantity, 50);
    EXPECT_EQ(result.trades()[2].quantity, 200);
    EXPECT_EQ(result.trades()[3].quantity, 50);

    EXPECT_EQ(result.executedQuantity(), 400);
    EXPECT_TRUE(result.fullyFilled());

    EXPECT_EQ(book.bidLevelCount(), 1u);
    EXPECT_EQ(book.bestBid(), 9998);
    EXPECT_EQ(book.bidQuantityAt(9998), 25);
}

TEST(OrderBookTest, PartiallyFilledSellLimitRests) {
    OrderBook book;

    book.addLimitOrder(Order{1, Side::Buy, 100, 10000});
    book.addLimitOrder(Order{2, Side::Buy, 200, 9998});

    const auto result = book.submitOrder(
        Order{9, Side::Sell, 250, 9999}
    );

    ASSERT_EQ(result.trades().size(), 1u);

    EXPECT_EQ(result.executedQuantity(), 100);
    EXPECT_EQ(result.restingQuantity(), 150);
    EXPECT_EQ(result.canceledQuantity(), 0);

    EXPECT_EQ(book.bestBid(), 9998);
    EXPECT_EQ(book.bestAsk(), 9999);
    EXPECT_EQ(book.askQuantityAt(9999), 150);
    EXPECT_EQ(book.bidQuantityAt(9998), 200);
    EXPECT_EQ(book.spread(), 1);
}

TEST(OrderBookTest, PreservesFifoAcrossSubmissions) {
    OrderBook book;

    book.addLimitOrder(Order{50, Side::Sell, 100, 10002});
    book.addLimitOrder(Order{10, Side::Sell, 100, 10002});

    const auto first = book.submitOrder(
        Order{90, Side::Buy, 60, std::nullopt}
    );

    ASSERT_EQ(first.trades().size(), 1u);
    EXPECT_EQ(first.trades().front().makerOrderId, 50u);
    EXPECT_EQ(book.askQuantityAt(10002), 140);

    const auto second = book.submitOrder(
        Order{91, Side::Buy, 75, std::nullopt}
    );

    ASSERT_EQ(second.trades().size(), 2u);

    EXPECT_EQ(second.trades()[0].makerOrderId, 50u);
    EXPECT_EQ(second.trades()[0].quantity, 40);

    EXPECT_EQ(second.trades()[1].makerOrderId, 10u);
    EXPECT_EQ(second.trades()[1].quantity, 35);

    EXPECT_EQ(book.askQuantityAt(10002), 65);
}

TEST(OrderBookTest, InvalidSubmissionPreservesBook) {
    OrderBook book;

    book.addLimitOrder(Order{5, Side::Sell, 100, 10002});

    const Order invalid{9, Side::Buy, 0, std::nullopt};

    EXPECT_THROW(
        static_cast<void>(book.submitOrder(invalid)),
        std::invalid_argument
    );

    EXPECT_EQ(book.bestAsk(), 10002);
    EXPECT_EQ(book.askQuantityAt(10002), 100);
    EXPECT_EQ(book.askLevelCount(), 1u);
    EXPECT_EQ(book.bidLevelCount(), 0u);
}

TEST(OrderBookTest, StartsWithEmptyOrderIndex) {
    const OrderBook book;

    EXPECT_EQ(book.activeOrderCount(), 0u);
    EXPECT_FALSE(book.hasOrder(1));
}

TEST(OrderBookTest, RegistersRestingOrders) {
    OrderBook book;

    book.addLimitOrder(Order{1, Side::Buy, 100, 10000});
    book.addLimitOrder(Order{2, Side::Sell, 50, 10002});

    EXPECT_TRUE(book.hasOrder(1));
    EXPECT_TRUE(book.hasOrder(2));
    EXPECT_EQ(book.activeOrderCount(), 2u);
}

TEST(OrderBookTest, IndexesOrdersSharingPriceLevel) {
    OrderBook book;

    book.addLimitOrder(Order{1, Side::Buy, 100, 10000});
    book.addLimitOrder(Order{2, Side::Buy, 50, 10000});

    EXPECT_EQ(book.bidLevelCount(), 1u);
    EXPECT_EQ(book.activeOrderCount(), 2u);

    EXPECT_TRUE(book.hasOrder(1));
    EXPECT_TRUE(book.hasOrder(2));
}

TEST(OrderBookTest, RejectsDuplicateRestingOrderId) {
    OrderBook book;

    book.addLimitOrder(Order{1, Side::Buy, 100, 10000});

    const Order duplicate{1, Side::Buy, 200, 9999};

    EXPECT_THROW(
        book.addLimitOrder(duplicate),
        std::invalid_argument
    );

    EXPECT_EQ(book.activeOrderCount(), 1u);
    EXPECT_EQ(book.bidLevelCount(), 1u);
    EXPECT_EQ(book.bidQuantityAt(10000), 100);
    EXPECT_EQ(book.bidQuantityAt(9999), 0);
}

TEST(OrderBookTest, RejectsDuplicateBeforeMatching) {
    OrderBook book;

    book.addLimitOrder(Order{5, Side::Sell, 100, 10002});
    book.addLimitOrder(Order{7, Side::Sell, 100, 10003});

    const Order duplicate{7, Side::Buy, 150, std::nullopt};

    EXPECT_THROW(
        static_cast<void>(book.submitOrder(duplicate)),
        std::invalid_argument
    );

    EXPECT_EQ(book.askQuantityAt(10002), 100);
    EXPECT_EQ(book.askQuantityAt(10003), 100);
    EXPECT_EQ(book.activeOrderCount(), 2u);

    EXPECT_TRUE(book.hasOrder(5));
    EXPECT_TRUE(book.hasOrder(7));
}

TEST(OrderBookTest, PartialFillPreservesActiveOrderId) {
    OrderBook book;

    book.addLimitOrder(Order{5, Side::Sell, 100, 10002});

    const auto result = book.submitOrder(
        Order{9, Side::Buy, 60, std::nullopt}
    );

    EXPECT_EQ(result.executedQuantity(), 60);
    EXPECT_TRUE(book.hasOrder(5));
    EXPECT_FALSE(book.hasOrder(9));

    EXPECT_EQ(book.activeOrderCount(), 1u);
    EXPECT_EQ(book.askQuantityAt(10002), 40);
}

TEST(OrderBookTest, CompleteFillRemovesActiveOrderId) {
    OrderBook book;

    book.addLimitOrder(Order{5, Side::Sell, 100, 10002});

    const auto result = book.submitOrder(
        Order{9, Side::Buy, 100, std::nullopt}
    );

    EXPECT_TRUE(result.fullyFilled());
    EXPECT_FALSE(book.hasOrder(5));
    EXPECT_FALSE(book.hasOrder(9));

    EXPECT_EQ(book.activeOrderCount(), 0u);
    EXPECT_TRUE(book.empty());
}

TEST(OrderBookTest, RegistersRestingLimitRemainder) {
    OrderBook book;

    book.addLimitOrder(Order{5, Side::Sell, 100, 10002});

    const auto result = book.submitOrder(
        Order{9, Side::Buy, 150, 10003}
    );

    EXPECT_EQ(result.executedQuantity(), 100);
    EXPECT_EQ(result.restingQuantity(), 50);

    EXPECT_FALSE(book.hasOrder(5));
    EXPECT_TRUE(book.hasOrder(9));

    EXPECT_EQ(book.activeOrderCount(), 1u);
    EXPECT_EQ(book.bidQuantityAt(10003), 50);
}

TEST(OrderBookTest, FailedInsertionRollsBackOrderIndex) {
    OrderBook book;

    book.addLimitOrder(Order{5, Side::Sell, 100, 10002});

    const Order crossing{9, Side::Buy, 100, 10003};

    EXPECT_THROW(
        book.addLimitOrder(crossing),
        std::invalid_argument
    );

    EXPECT_FALSE(book.hasOrder(9));
    EXPECT_TRUE(book.hasOrder(5));

    EXPECT_EQ(book.activeOrderCount(), 1u);
    EXPECT_EQ(book.askQuantityAt(10002), 100);
}

TEST(OrderBookTest, MultiLevelExecutionUpdatesOrderIndex) {
    OrderBook book;

    book.addLimitOrder(Order{5, Side::Sell, 100, 10002});
    book.addLimitOrder(Order{7, Side::Sell, 50, 10002});
    book.addLimitOrder(Order{6, Side::Sell, 150, 10003});
    book.addLimitOrder(Order{8, Side::Sell, 300, 10004});

    const auto result = book.submitOrder(
        Order{9, Side::Buy, 400, std::nullopt}
    );

    EXPECT_TRUE(result.fullyFilled());

    EXPECT_FALSE(book.hasOrder(5));
    EXPECT_FALSE(book.hasOrder(7));
    EXPECT_FALSE(book.hasOrder(6));

    EXPECT_TRUE(book.hasOrder(8));
    EXPECT_FALSE(book.hasOrder(9));

    EXPECT_EQ(book.activeOrderCount(), 1u);
    EXPECT_EQ(book.askQuantityAt(10004), 200);
}

TEST(OrderBookTest, CancelsRestingBid) {
    OrderBook book;

    book.addLimitOrder(Order{1, Side::Buy, 100, 10000});

    EXPECT_TRUE(book.cancelOrder(1));

    EXPECT_FALSE(book.hasOrder(1));
    EXPECT_EQ(book.activeOrderCount(), 0u);
    EXPECT_EQ(book.bidLevelCount(), 0u);
    EXPECT_TRUE(book.empty());
}

TEST(OrderBookTest, CancelsRestingAsk) {
    OrderBook book;

    book.addLimitOrder(Order{5, Side::Sell, 100, 10002});

    EXPECT_TRUE(book.cancelOrder(5));

    EXPECT_FALSE(book.hasOrder(5));
    EXPECT_EQ(book.activeOrderCount(), 0u);
    EXPECT_EQ(book.askLevelCount(), 0u);
    EXPECT_TRUE(book.empty());
}

TEST(OrderBookTest, RejectsUnknownCancellation) {
    OrderBook book;

    book.addLimitOrder(Order{1, Side::Buy, 100, 10000});

    EXPECT_FALSE(book.cancelOrder(99));

    EXPECT_TRUE(book.hasOrder(1));
    EXPECT_EQ(book.activeOrderCount(), 1u);
    EXPECT_EQ(book.bidQuantityAt(10000), 100);
}

TEST(OrderBookTest, RejectsRepeatedCancellation) {
    OrderBook book;

    book.addLimitOrder(Order{1, Side::Buy, 100, 10000});

    EXPECT_TRUE(book.cancelOrder(1));
    EXPECT_FALSE(book.cancelOrder(1));

    EXPECT_TRUE(book.empty());
    EXPECT_EQ(book.activeOrderCount(), 0u);
}

TEST(OrderBookTest, CancellationUpdatesBestBid) {
    OrderBook book;

    book.addLimitOrder(Order{1, Side::Buy, 100, 10000});
    book.addLimitOrder(Order{2, Side::Buy, 200, 9999});

    EXPECT_EQ(book.bestBid(), 10000);

    EXPECT_TRUE(book.cancelOrder(1));

    EXPECT_EQ(book.bestBid(), 9999);
    EXPECT_EQ(book.bidLevelCount(), 1u);
    EXPECT_EQ(book.activeOrderCount(), 1u);
}

TEST(OrderBookTest, CancellationUpdatesBestAsk) {
    OrderBook book;

    book.addLimitOrder(Order{5, Side::Sell, 100, 10002});
    book.addLimitOrder(Order{6, Side::Sell, 150, 10003});

    EXPECT_EQ(book.bestAsk(), 10002);

    EXPECT_TRUE(book.cancelOrder(5));

    EXPECT_EQ(book.bestAsk(), 10003);
    EXPECT_EQ(book.askLevelCount(), 1u);
    EXPECT_EQ(book.activeOrderCount(), 1u);
}

TEST(OrderBookTest, CancellationPreservesOtherOrdersAtLevel) {
    OrderBook book;

    book.addLimitOrder(Order{1, Side::Buy, 100, 10000});
    book.addLimitOrder(Order{2, Side::Buy, 50, 10000});

    EXPECT_TRUE(book.cancelOrder(1));

    EXPECT_FALSE(book.hasOrder(1));
    EXPECT_TRUE(book.hasOrder(2));

    EXPECT_EQ(book.bidLevelCount(), 1u);
    EXPECT_EQ(book.bidQuantityAt(10000), 50);
    EXPECT_EQ(book.activeOrderCount(), 1u);
}

TEST(OrderBookTest, CancelsPartiallyExecutedOrder) {
    OrderBook book;

    book.addLimitOrder(Order{5, Side::Sell, 100, 10002});

    const auto result = book.submitOrder(
        Order{9, Side::Buy, 60, std::nullopt}
    );

    EXPECT_EQ(result.executedQuantity(), 60);
    EXPECT_EQ(book.askQuantityAt(10002), 40);

    EXPECT_TRUE(book.cancelOrder(5));

    EXPECT_FALSE(book.hasOrder(5));
    EXPECT_TRUE(book.empty());
    EXPECT_EQ(book.activeOrderCount(), 0u);

    EXPECT_EQ(result.executedQuantity(), 60);
}

TEST(OrderBookTest, CancellationPreservesFifoMatching) {
    OrderBook book;

    book.addLimitOrder(Order{50, Side::Sell, 100, 10002});
    book.addLimitOrder(Order{10, Side::Sell, 100, 10002});
    book.addLimitOrder(Order{30, Side::Sell, 100, 10002});

    EXPECT_TRUE(book.cancelOrder(10));

    const auto result = book.submitOrder(
        Order{90, Side::Buy, 150, std::nullopt}
    );

    ASSERT_EQ(result.trades().size(), 2u);

    EXPECT_EQ(result.trades()[0].makerOrderId, 50u);
    EXPECT_EQ(result.trades()[0].quantity, 100);

    EXPECT_EQ(result.trades()[1].makerOrderId, 30u);
    EXPECT_EQ(result.trades()[1].quantity, 50);

    EXPECT_EQ(book.askQuantityAt(10002), 50);
    EXPECT_EQ(book.activeOrderCount(), 1u);
}

TEST(OrderBookTest, AllowsOrderIdReuseAfterCancellation) {
    OrderBook book;

    book.addLimitOrder(Order{1, Side::Buy, 100, 10000});

    EXPECT_TRUE(book.cancelOrder(1));

    book.addLimitOrder(Order{1, Side::Sell, 150, 10005});

    EXPECT_TRUE(book.hasOrder(1));
    EXPECT_EQ(book.activeOrderCount(), 1u);
    EXPECT_EQ(book.bestAsk(), 10005);
    EXPECT_EQ(book.askQuantityAt(10005), 150);
}

TEST(OrderBookTest, IndexedCancellationPreservesNeighbors) {
    OrderBook book;

    book.addLimitOrder(Order{1, Side::Buy, 100, 10000});
    book.addLimitOrder(Order{2, Side::Buy, 200, 10000});
    book.addLimitOrder(Order{3, Side::Buy, 300, 10000});

    ASSERT_TRUE(book.cancelOrder(2));

    EXPECT_TRUE(book.hasOrder(1));
    EXPECT_FALSE(book.hasOrder(2));
    EXPECT_TRUE(book.hasOrder(3));

    EXPECT_EQ(book.bidQuantityAt(10000), 400);

    EXPECT_TRUE(book.cancelOrder(1));
    EXPECT_TRUE(book.cancelOrder(3));

    EXPECT_TRUE(book.empty());
    EXPECT_EQ(book.activeOrderCount(), 0u);
}

TEST(OrderBookTest, IndexedCancellationRejectsRepeatedRemoval) {
    OrderBook book;

    book.addLimitOrder(Order{1, Side::Sell, 100, 10000});

    ASSERT_TRUE(book.cancelOrder(1));

    EXPECT_FALSE(book.cancelOrder(1));
    EXPECT_FALSE(book.hasOrder(1));

    EXPECT_TRUE(book.empty());
    EXPECT_EQ(book.activeOrderCount(), 0u);
}

TEST(OrderBookTest, IndexedCancellationAfterPartialFill) {
    OrderBook book;

    book.addLimitOrder(Order{1, Side::Sell, 100, 10000});

    const auto result = book.submitOrder(
        Order{2, Side::Buy, 40, std::nullopt}
    );

    ASSERT_EQ(result.executedQuantity(), 40);

    EXPECT_TRUE(book.hasOrder(1));
    EXPECT_EQ(book.askQuantityAt(10000), 60);

    EXPECT_TRUE(book.cancelOrder(1));

    EXPECT_FALSE(book.hasOrder(1));
    EXPECT_EQ(book.askQuantityAt(10000), 0);
    EXPECT_TRUE(book.empty());
}

TEST(OrderBookTest, FullyExecutedOrderCannotBeCanceledAgain) {
    OrderBook book;

    book.addLimitOrder(Order{1, Side::Sell, 100, 10000});

    const auto result = book.submitOrder(
        Order{2, Side::Buy, 100, std::nullopt}
    );

    ASSERT_EQ(result.executedQuantity(), 100);

    EXPECT_FALSE(book.hasOrder(1));
    EXPECT_FALSE(book.cancelOrder(1));

    EXPECT_EQ(book.activeOrderCount(), 0u);
    EXPECT_TRUE(book.empty());
}

TEST(OrderBookTest, ReusesCanceledIdAtDifferentPrice) {
    OrderBook book;

    book.addLimitOrder(Order{1, Side::Buy, 100, 10000});

    ASSERT_TRUE(book.cancelOrder(1));

    book.addLimitOrder(Order{1, Side::Buy, 250, 9950});

    EXPECT_TRUE(book.hasOrder(1));
    EXPECT_EQ(book.bidQuantityAt(10000), 0);
    EXPECT_EQ(book.bidQuantityAt(9950), 250);

    EXPECT_TRUE(book.cancelOrder(1));

    EXPECT_TRUE(book.empty());
}

TEST(OrderBookTest, ReusesFilledIdOnOppositeSide) {
    OrderBook book;

    book.addLimitOrder(Order{1, Side::Sell, 100, 10000});

    const auto result = book.submitOrder(
        Order{2, Side::Buy, 100, std::nullopt}
    );

    ASSERT_TRUE(result.fullyFilled());

    book.addLimitOrder(Order{1, Side::Buy, 75, 9900});

    EXPECT_TRUE(book.hasOrder(1));
    EXPECT_EQ(book.bidQuantityAt(9900), 75);

    EXPECT_TRUE(book.cancelOrder(1));

    EXPECT_TRUE(book.empty());
}

TEST(OrderBookTest, IndexedCancellationPreservesFifoExecution) {
    OrderBook book;

    book.addLimitOrder(Order{1, Side::Sell, 100, 10000});
    book.addLimitOrder(Order{2, Side::Sell, 100, 10000});
    book.addLimitOrder(Order{3, Side::Sell, 100, 10000});
    book.addLimitOrder(Order{4, Side::Sell, 100, 10000});

    ASSERT_TRUE(book.cancelOrder(2));

    const auto result = book.submitOrder(
        Order{5, Side::Buy, 250, std::nullopt}
    );

    ASSERT_EQ(result.trades().size(), 3u);

    EXPECT_EQ(result.trades()[0].makerOrderId, 1u);
    EXPECT_EQ(result.trades()[1].makerOrderId, 3u);
    EXPECT_EQ(result.trades()[2].makerOrderId, 4u);

    EXPECT_EQ(result.executedQuantity(), 250);

    EXPECT_FALSE(book.hasOrder(1));
    EXPECT_FALSE(book.hasOrder(2));
    EXPECT_FALSE(book.hasOrder(3));
    EXPECT_TRUE(book.hasOrder(4));

    EXPECT_EQ(book.askQuantityAt(10000), 50);

    EXPECT_TRUE(book.cancelOrder(4));
    EXPECT_TRUE(book.empty());
}

TEST(OrderBookTest, IndexedCancellationSurvivesLargeInsertions) {
    OrderBook book;

    constexpr OrderId count = 10000;

    for (OrderId id = 1; id <= count; ++id) {
        book.addLimitOrder(
            Order{id, Side::Buy, 10, 10000}
        );
    }

    ASSERT_EQ(book.activeOrderCount(), 10000u);
    ASSERT_EQ(book.bidQuantityAt(10000), 100000);

    for (OrderId id = 2; id <= count; id += 2) {
        ASSERT_TRUE(book.cancelOrder(id));
    }

    EXPECT_EQ(book.activeOrderCount(), 5000u);
    EXPECT_EQ(book.bidQuantityAt(10000), 50000);

    for (OrderId id = 1; id <= count; id += 2) {
        ASSERT_TRUE(book.hasOrder(id));
        ASSERT_TRUE(book.cancelOrder(id));
    }

    EXPECT_TRUE(book.empty());
    EXPECT_EQ(book.activeOrderCount(), 0u);
}

TEST(OrderBookTest, RecreatesPriceLevelWithoutStaleIterators) {
    OrderBook book;

    for (OrderId id = 1; id <= 1000; ++id) {
        book.addLimitOrder(
            Order{id, Side::Sell, 25, 10000}
        );

        ASSERT_EQ(book.askLevelCount(), 1u);
        ASSERT_TRUE(book.hasOrder(id));

        ASSERT_TRUE(book.cancelOrder(id));

        ASSERT_EQ(book.askLevelCount(), 0u);
        ASSERT_EQ(book.activeOrderCount(), 0u);
        ASSERT_TRUE(book.empty());
    }
}

TEST(OrderBookTest, PreventsUnsafeCopyAndMoveOperations) {
    static_assert(
        !std::is_copy_constructible_v<OrderBook>
    );

    static_assert(
        !std::is_copy_assignable_v<OrderBook>
    );

    static_assert(
        !std::is_move_constructible_v<OrderBook>
    );

    static_assert(
        !std::is_move_assignable_v<OrderBook>
    );

    SUCCEED();
}

} // namespace
} // namespace riskbook