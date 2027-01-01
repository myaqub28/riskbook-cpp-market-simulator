#include "riskbook/OrderBook.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <random>
#include <string>
#include <vector>

namespace riskbook {
namespace {

// The control book never receives a preview. Replaying the same input there
// detects a preview that mutates the book and then predicts its altered state.
struct PairedBooks {
    OrderBook observed;
    OrderBook control;

    void add(const Order& order) {
        observed.addLimitOrder(order);
        control.addLimitOrder(order);
    }

    void cancel(OrderId id) {
        EXPECT_TRUE(observed.cancelOrder(id));
        EXPECT_TRUE(control.cancelOrder(id));
    }

    void compareState() const {
        EXPECT_EQ(observed.bestBid(), control.bestBid());
        EXPECT_EQ(observed.bestAsk(), control.bestAsk());
        EXPECT_EQ(observed.bidLevelCount(), control.bidLevelCount());
        EXPECT_EQ(observed.askLevelCount(), control.askLevelCount());
        EXPECT_EQ(observed.activeOrderCount(), control.activeOrderCount());
        // All scenarios below use prices in this range and maker IDs 1..30.
        for (Price price = 96; price <= 104; ++price) {
            EXPECT_EQ(observed.bidQuantityAt(price), control.bidQuantityAt(price));
            EXPECT_EQ(observed.askQuantityAt(price), control.askQuantityAt(price));
        }
        for (OrderId id = 1; id <= 30; ++id) {
            EXPECT_EQ(observed.hasOrder(id), control.hasOrder(id));
        }
    }

    void reconcile(Side side, Quantity request) {
        const auto preview = observed.previewMarketOrder(side, request);
        EXPECT_EQ(observed.previewMarketOrder(side, request), preview);
        compareState();

        const Order taker{31, side, request, std::nullopt};
        const auto expected = control.submitOrder(taker);
        const auto actual = observed.submitOrder(taker);
        EXPECT_EQ(actual.trades(), expected.trades());
        ASSERT_EQ(preview.size(), actual.trades().size());

        // At most 600 resting shares per generated book, each <= 104 cents.
        Quantity shares = 0;
        std::int64_t previewCents = 0;
        std::int64_t executionCents = 0;
        for (std::size_t i = 0; i < preview.size(); ++i) {
            SCOPED_TRACE("fill " + std::to_string(i));
            const auto& fill = preview[i];
            const auto& trade = actual.trades()[i];
            EXPECT_EQ(fill.makerOrderId, trade.makerOrderId);
            EXPECT_EQ(fill.priceCents, trade.price);
            EXPECT_EQ(fill.quantity, trade.quantity);
            EXPECT_EQ(trade.takerOrderId, taker.id);
            EXPECT_EQ(trade.takerSide, side);
            shares += fill.quantity;
            previewCents += fill.priceCents * fill.quantity;
            executionCents += trade.price * trade.quantity;
        }
        EXPECT_EQ(previewCents, executionCents);
        EXPECT_EQ(shares, actual.executedQuantity());
        EXPECT_EQ(request - shares, actual.canceledQuantity());
        EXPECT_EQ(actual.restingQuantity(), 0);
        EXPECT_EQ(actual.fullyFilled(), shares == request);
        EXPECT_FALSE(observed.hasOrder(taker.id));
        compareState();

        // Drain both sides to expose changes in residual FIFO ordering.
        for (Side drain : {Side::Buy, Side::Sell}) {
            const Order sweep{drain == Side::Buy ? 32U : 33U, drain, 1000, std::nullopt};
            const auto left = observed.submitOrder(sweep);
            const auto right = control.submitOrder(sweep);
            EXPECT_EQ(left.trades(), right.trades());
        }
        EXPECT_EQ(observed.activeOrderCount(), 0U);
        EXPECT_EQ(control.activeOrderCount(), 0U);
    }
};

void generatedCase(std::uint32_t seed, Side side) {
    SCOPED_TRACE("seed " + std::to_string(seed));
    std::mt19937 random{seed};
    PairedBooks books;
    for (OrderId id = 1; id <= 30; ++id) {
        const bool bid = random() % 2 == 0;
        const Quantity quantity = 1 + random() % 20;
        const Price offset = random() % 4;
        const Price price = bid ? 99 - offset : 101 + offset;
        books.add({id, bid ? Side::Buy : Side::Sell, quantity, price});
    }
    for (OrderId id = 1; id <= 30; ++id) {
        if (random() % 4 == 0) {
            books.cancel(id);
        }
    }
    const Quantity request = 1 + random() % 250;
    SCOPED_TRACE("request " + std::to_string(request));
    books.reconcile(side, request);
}

TEST(PreviewReconciliationTest, GeneratedBuys) {
    for (std::uint32_t seed = 537000; seed < 538000; ++seed) {
        generatedCase(seed, Side::Buy);
    }
}

TEST(PreviewReconciliationTest, GeneratedSells) {
    for (std::uint32_t seed = 537000; seed < 538000; ++seed) {
        generatedCase(seed, Side::Sell);
    }
}

TEST(PreviewReconciliationTest, EmptyOppositeSideCancelsEntireRequest) {
    PairedBooks books;
    books.add({1, Side::Buy, 5, 99});
    books.reconcile(Side::Buy, 12);
}

TEST(PreviewReconciliationTest, CanceledMiddleMakerAndPartialFront) {
    PairedBooks books;
    books.add({9, Side::Sell, 10, 101});
    books.add({2, Side::Sell, 20, 101});
    books.add({1, Side::Sell, 8, 101});
    books.add({5, Side::Sell, 3, 102});
    books.cancel(2);
    const Order prior{40, Side::Buy, 7, std::nullopt};
    for (auto* book : {&books.observed, &books.control}) {
        const auto result = book->submitOrder(prior);
        ASSERT_EQ(result.executedQuantity(), 7);
    }
    books.reconcile(Side::Buy, 6);
}

TEST(PreviewReconciliationTest, SellExhaustsMultipleBidLevels) {
    PairedBooks books;
    books.add({4, Side::Buy, 2, 98});
    books.add({3, Side::Buy, 5, 99});
    books.add({2, Side::Buy, 8, 99});
    books.reconcile(Side::Sell, 20);
}

TEST(PreviewReconciliationTest, UnchangedSeedReproducesExactMakers) {
    OrderBook first;
    OrderBook second;
    for (auto* book : {&first, &second}) {
        std::mt19937 random{537};
        for (OrderId id = 1; id <= 30; ++id) {
            const Quantity size = 1 + random() % 20;
            const Price price = 101 + random() % 4;
            book->addLimitOrder({id, Side::Sell, size, price});
        }
    }
    const auto fills = first.previewMarketOrder(Side::Buy, 25);
    EXPECT_FALSE(fills.empty());
    EXPECT_EQ(fills, second.previewMarketOrder(Side::Buy, 25));
}

} // namespace
} // namespace riskbook
