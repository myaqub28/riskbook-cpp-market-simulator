#include "riskbook/OrderBook.hpp"

#include <gtest/gtest.h>

#include <limits>
#include <stdexcept>
#include <vector>

namespace riskbook {
namespace {

TEST(OrderBookPreviewTest, EmptyBookReturnsEmptyForBothSides) {
    const OrderBook book;
    EXPECT_TRUE(book.previewMarketOrder(Side::Buy, 1).empty());
    EXPECT_TRUE(book.previewMarketOrder(Side::Sell, 1).empty());
}

TEST(OrderBookPreviewTest, RejectsInvalidSideAndQuantity) {
    OrderBook book;
    book.addLimitOrder({1, Side::Sell, 3, 100});
    EXPECT_THROW((void)book.previewMarketOrder(static_cast<Side>(42), 1),
                 std::invalid_argument);
    EXPECT_THROW((void)book.previewMarketOrder(Side::Buy, 0), std::invalid_argument);
    EXPECT_THROW((void)book.previewMarketOrder(Side::Sell, -1), std::invalid_argument);
    EXPECT_EQ(book.askQuantityAt(100), 3);
}

TEST(OrderBookPreviewTest, IgnoresSameSideLiquidity) {
    OrderBook book;
    book.addLimitOrder({1, Side::Buy, 8, 99});
    EXPECT_TRUE(book.previewMarketOrder(Side::Buy, 8).empty());
}

TEST(OrderBookPreviewTest, BuyUsesAscendingAsksAndFifo) {
    OrderBook book;
    book.addLimitOrder({1, Side::Sell, 500, 10005});
    book.addLimitOrder({8, Side::Sell, 300, 10000});
    book.addLimitOrder({9, Side::Sell, 100, 10001});
    book.addLimitOrder({2, Side::Sell, 300, 10001});
    const std::vector<PreviewFill> expected{
        {10000, 300, 8}, {10001, 100, 9}, {10001, 300, 2}, {10005, 300, 1}
    };
    EXPECT_EQ(book.previewMarketOrder(Side::Buy, 1000), expected);
}

TEST(OrderBookPreviewTest, SellUsesDescendingBidsAndFifo) {
    OrderBook book;
    book.addLimitOrder({1, Side::Buy, 9, 98});
    book.addLimitOrder({7, Side::Buy, 3, 99});
    book.addLimitOrder({2, Side::Buy, 5, 99});
    const std::vector<PreviewFill> expected{{99, 3, 7}, {99, 5, 2}, {98, 1, 1}};
    EXPECT_EQ(book.previewMarketOrder(Side::Sell, 9), expected);
}

TEST(OrderBookPreviewTest, StopsWithinFirstMaker) {
    OrderBook book;
    book.addLimitOrder({1, Side::Sell, 7, 100});
    book.addLimitOrder({2, Side::Sell, 5, 100});
    const std::vector<PreviewFill> expected{{100, 3, 1}};
    EXPECT_EQ(book.previewMarketOrder(Side::Buy, 3), expected);
}

TEST(OrderBookPreviewTest, StopsExactlyAtLevelBoundary) {
    OrderBook book;
    book.addLimitOrder({1, Side::Sell, 7, 100});
    book.addLimitOrder({2, Side::Sell, 5, 101});
    const std::vector<PreviewFill> expected{{100, 7, 1}};
    EXPECT_EQ(book.previewMarketOrder(Side::Buy, 7), expected);
}

TEST(OrderBookPreviewTest, ReportsOnlyAvailableDepth) {
    OrderBook book;
    book.addLimitOrder({1, Side::Buy, 2, 98});
    book.addLimitOrder({2, Side::Buy, 1, 99});
    const std::vector<PreviewFill> expected{{99, 1, 2}, {98, 2, 1}};
    EXPECT_EQ(book.previewMarketOrder(Side::Sell, 100), expected);
}

TEST(OrderBookPreviewTest, RepeatedPreviewsPreserveDepthAndCancellationIndex) {
    OrderBook book;
    book.addLimitOrder({1, Side::Buy, 4, 99});
    book.addLimitOrder({2, Side::Sell, 5, 101});
    book.addLimitOrder({3, Side::Sell, 6, 101});
    const auto first = book.previewMarketOrder(Side::Buy, 9);
    EXPECT_EQ(book.previewMarketOrder(Side::Buy, 9), first);
    EXPECT_EQ(book.bestBid(), 99);
    EXPECT_EQ(book.bestAsk(), 101);
    EXPECT_EQ(book.bidQuantityAt(99), 4);
    EXPECT_EQ(book.askQuantityAt(101), 11);
    EXPECT_EQ(book.activeOrderCount(), 3U);
    EXPECT_EQ(book.askLevelCount(), 1U);
    EXPECT_EQ(book.bidLevelCount(), 1U);
    EXPECT_TRUE(book.hasOrder(1));
    EXPECT_TRUE(book.cancelOrder(2));
    EXPECT_EQ(book.askQuantityAt(101), 6);
    EXPECT_TRUE(book.cancelOrder(3));
    EXPECT_TRUE(book.cancelOrder(1));
    EXPECT_EQ(book.activeOrderCount(), 0U);
}

TEST(OrderBookPreviewTest, SnapshotSurvivesCancellationAndIdReuse) {
    OrderBook book;
    book.addLimitOrder({1, Side::Sell, 5, 101});
    const auto snapshot = book.previewMarketOrder(Side::Buy, 10);
    ASSERT_TRUE(book.cancelOrder(1));
    book.addLimitOrder({1, Side::Sell, 2, 102});
    const std::vector<PreviewFill> original{{101, 5, 1}};
    const std::vector<PreviewFill> current{{102, 2, 1}};
    EXPECT_EQ(snapshot, original);
    EXPECT_EQ(book.previewMarketOrder(Side::Buy, 10), current);
}

TEST(OrderBookPreviewTest, UsesResidualQuantityAfterPriorTrade) {
    OrderBook book;
    book.addLimitOrder({1, Side::Sell, 5, 101});
    book.addLimitOrder({2, Side::Sell, 3, 101});
    const auto result = book.submitOrder({3, Side::Buy, 4, std::nullopt});
    EXPECT_EQ(result.executedQuantity(), 4);
    const std::vector<PreviewFill> expected{{101, 1, 1}, {101, 2, 2}};
    EXPECT_EQ(book.previewMarketOrder(Side::Buy, 3), expected);
}

TEST(OrderBookPreviewTest, MaximumRequestDoesNotSumAllBookDepth) {
    OrderBook book;
    constexpr auto limit = std::numeric_limits<Quantity>::max();
    book.addLimitOrder({1, Side::Sell, limit - 1, 100});
    book.addLimitOrder({2, Side::Sell, 10, 101});
    const std::vector<PreviewFill> expected{{100, limit - 1, 1}, {101, 1, 2}};
    EXPECT_EQ(book.previewMarketOrder(Side::Buy, limit), expected);
}

} // namespace
} // namespace riskbook
