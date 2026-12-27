#include "riskbook/Portfolio.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <initializer_list>
#include <limits>
#include <stdexcept>

namespace riskbook {
namespace {

constexpr auto maximum = std::numeric_limits<std::int64_t>::max();
constexpr auto minimum = std::numeric_limits<std::int64_t>::min();

template <typename Error>
void expectRejected(Portfolio& account, Side side, Price price, Quantity quantity) {
    const auto entry = account.averageEntryCents();
    const auto realized = account.realizedPnlCents();
    const auto initial = account.initialCashCents();
    const auto cash = account.cashCents();
    const auto position = account.position();
    EXPECT_THROW(account.applyFill(side, price, quantity), Error);
    EXPECT_EQ(account.averageEntryCents(), entry);
    EXPECT_EQ(account.realizedPnlCents(), realized);
    EXPECT_EQ(account.initialCashCents(), initial);
    EXPECT_EQ(account.cashCents(), cash);
    EXPECT_EQ(account.position(), position);
}

TEST(PortfolioTest, StartsFlat) {
    const Portfolio account(100000);
    EXPECT_EQ(account.initialCashCents(), 100000);
    EXPECT_EQ(account.cashCents(), 100000);
    EXPECT_EQ(account.position(), 0);
}

TEST(PortfolioTest, RejectsNegativeOpeningCash) {
    EXPECT_THROW((void)Portfolio(-1), std::invalid_argument);
    EXPECT_THROW((void)Portfolio(minimum), std::invalid_argument);
}

TEST(PortfolioTest, BuyDebitsOnlyFilledShares) {
    Portfolio account(100000);
    account.applyFill(Side::Buy, 1001, 3);
    EXPECT_EQ(account.cashCents(), 96997);
    EXPECT_EQ(account.position(), 3);
    EXPECT_EQ(account.initialCashCents(), 100000);
}

TEST(PortfolioTest, AccumulatesFillsAtDifferentPrices) {
    Portfolio account(100000);
    account.applyFill(Side::Buy, 1001, 3);
    account.applyFill(Side::Buy, 1002, 7);
    EXPECT_EQ(account.cashCents(), 89983);
    EXPECT_EQ(account.position(), 10);
}

TEST(PortfolioTest, AllowsNegativeCash) {
    Portfolio account(0);
    account.applyFill(Side::Buy, 25, 4);
    EXPECT_EQ(account.cashCents(), -100);
    EXPECT_EQ(account.position(), 4);
}

TEST(PortfolioTest, OpensAndPartiallyCoversShort) {
    Portfolio account(0);
    account.applyFill(Side::Sell, 125, 10);
    EXPECT_EQ(account.cashCents(), 1250);
    EXPECT_EQ(account.position(), -10);
    account.applyFill(Side::Buy, 100, 4);
    EXPECT_EQ(account.cashCents(), 850);
    EXPECT_EQ(account.position(), -6);
}

TEST(PortfolioTest, ReversesShortToLong) {
    Portfolio account(1000);
    account.applyFill(Side::Sell, 90, 2);
    account.applyFill(Side::Buy, 100, 5);
    EXPECT_EQ(account.cashCents(), 680);
    EXPECT_EQ(account.position(), 3);
}

TEST(PortfolioTest, ReconcilesDocumentedRoundTrip) {
    Portfolio account(100000);
    account.applyFill(Side::Buy, 1000, 10);
    account.applyFill(Side::Buy, 1200, 10);
    account.applyFill(Side::Sell, 1300, 5);
    EXPECT_EQ(account.cashCents(), 84500);
    EXPECT_EQ(account.position(), 15);
    account.applyFill(Side::Sell, 1200, 20);
    EXPECT_EQ(account.cashCents(), 108500);
    EXPECT_EQ(account.position(), -5);
    account.applyFill(Side::Buy, 1000, 5);
    EXPECT_EQ(account.cashCents(), 103500);
    EXPECT_EQ(account.position(), 0);
    EXPECT_EQ(account.initialCashCents(), 100000);
}

TEST(PortfolioTest, RejectsInvalidSide) {
    Portfolio account(123);
    expectRejected<std::invalid_argument>(account, static_cast<Side>(99), 1, 1);
}

TEST(PortfolioTest, RejectsNonpositivePrices) {
    Portfolio account(123);
    expectRejected<std::invalid_argument>(account, Side::Buy, 0, 1);
    expectRejected<std::invalid_argument>(account, Side::Sell, minimum, 1);
}

TEST(PortfolioTest, RejectsNonpositiveQuantities) {
    Portfolio account(123);
    expectRejected<std::invalid_argument>(account, Side::Buy, 1, 0);
    expectRejected<std::invalid_argument>(account, Side::Sell, 1, minimum);
}

TEST(PortfolioTest, RejectsNotionalOverflowBeforeMultiplication) {
    Portfolio account(maximum);
    expectRejected<std::overflow_error>(account, Side::Buy, maximum / 2 + 1, 2);
    expectRejected<std::overflow_error>(account, Side::Sell, 2, maximum);
}

TEST(PortfolioTest, AcceptsMaximumNotionalAndRoundTrips) {
    Portfolio account(maximum);
    account.applyFill(Side::Buy, maximum, 1);
    EXPECT_EQ(account.cashCents(), 0);
    account.applyFill(Side::Sell, maximum, 1);
    EXPECT_EQ(account.cashCents(), maximum);
    EXPECT_EQ(account.position(), 0);
}

TEST(PortfolioTest, RejectsCashOverflow) {
    Portfolio account(maximum);
    expectRejected<std::overflow_error>(account, Side::Sell, 1, 1);
}

TEST(PortfolioTest, ReachesMinimumCashAndRejectsUnderflow) {
    Portfolio account(0);
    account.applyFill(Side::Buy, maximum, 1);
    account.applyFill(Side::Buy, 1, 1);
    EXPECT_EQ(account.cashCents(), minimum);
    expectRejected<std::overflow_error>(account, Side::Buy, 1, 1);
}

TEST(PortfolioTest, RejectsPositionOverflowWithoutDebitingCash) {
    Portfolio account(maximum);
    account.applyFill(Side::Buy, 1, maximum);
    EXPECT_EQ(account.position(), maximum);
    expectRejected<std::overflow_error>(account, Side::Buy, 1, 1);
}

TEST(PortfolioTest, RejectsPositionUnderflowWithoutCreditingCash) {
    Portfolio account(0);
    // Create a realized loss of three cents to leave room for sale proceeds.
    account.applyFill(Side::Buy, 4, 1);
    account.applyFill(Side::Sell, 1, 1);
    account.applyFill(Side::Sell, 1, maximum);
    account.applyFill(Side::Sell, 1, 1);
    EXPECT_EQ(account.position(), minimum);
    EXPECT_EQ(account.cashCents(), maximum - 2);
    expectRejected<std::overflow_error>(account, Side::Sell, 1, 1);
    account.applyFill(Side::Buy, 1, 1);
    EXPECT_EQ(account.position(), minimum + 1);
}

constexpr long double tolerance = 0.000001L;

TEST(PortfolioTest, StartsWithoutBasisOrProfit) {
    const Portfolio account(100);
    EXPECT_FALSE(account.averageEntryCents().has_value());
    EXPECT_EQ(account.realizedPnlCents(), 0);
}

TEST(PortfolioTest, WeightsUnequalLongFills) {
    Portfolio account(0);
    account.applyFill(Side::Buy, 100, 1);
    account.applyFill(Side::Buy, 120, 3);
    EXPECT_EQ(account.averageEntryCents().value(), 115);
    EXPECT_EQ(account.realizedPnlCents(), 0);
}

TEST(PortfolioTest, WeightsUnequalShortFills) {
    Portfolio account(0);
    account.applyFill(Side::Sell, 110, 3);
    account.applyFill(Side::Sell, 130, 1);
    EXPECT_EQ(account.averageEntryCents().value(), 115);
    EXPECT_EQ(account.realizedPnlCents(), 0);
}

TEST(PortfolioTest, PreservesFractionalBasisOnPartialSale) {
    Portfolio account(0);
    account.applyFill(Side::Buy, 100, 2);
    account.applyFill(Side::Buy, 101, 1);
    account.applyFill(Side::Sell, 101, 2);
    EXPECT_NEAR(account.averageEntryCents().value(), 301.0L / 3, tolerance);
    EXPECT_NEAR(account.realizedPnlCents(), 4.0L / 3, tolerance);
}

TEST(PortfolioTest, PartialSaleRealizesLoss) {
    Portfolio account(0);
    account.applyFill(Side::Buy, 100, 10);
    account.applyFill(Side::Sell, 80, 3);
    EXPECT_EQ(account.averageEntryCents().value(), 100);
    EXPECT_EQ(account.realizedPnlCents(), -60);
}

TEST(PortfolioTest, PartialCoverRealizesGain) {
    Portfolio account(0);
    account.applyFill(Side::Sell, 105, 10);
    account.applyFill(Side::Buy, 95, 4);
    EXPECT_EQ(account.averageEntryCents().value(), 105);
    EXPECT_EQ(account.realizedPnlCents(), 40);
}

TEST(PortfolioTest, PartialCoverRealizesLoss) {
    Portfolio account(0);
    account.applyFill(Side::Sell, 100, 10);
    account.applyFill(Side::Buy, 125, 3);
    EXPECT_EQ(account.averageEntryCents().value(), 100);
    EXPECT_EQ(account.realizedPnlCents(), -75);
}

TEST(PortfolioTest, LongToShortUsesResidualEntry) {
    Portfolio account(100000);
    account.applyFill(Side::Buy, 1000, 10);
    account.applyFill(Side::Buy, 1200, 10);
    account.applyFill(Side::Sell, 1300, 5);
    EXPECT_EQ(account.realizedPnlCents(), 1000);
    account.applyFill(Side::Sell, 1200, 20);
    EXPECT_EQ(account.position(), -5);
    EXPECT_EQ(account.averageEntryCents().value(), 1200);
    EXPECT_EQ(account.realizedPnlCents(), 2500);
    account.applyFill(Side::Buy, 1000, 5);
    EXPECT_FALSE(account.averageEntryCents().has_value());
    EXPECT_EQ(account.realizedPnlCents(), 3500);
}

TEST(PortfolioTest, ShortToLongClosesOnlyOldShares) {
    Portfolio account(0);
    account.applyFill(Side::Sell, 120, 3);
    account.applyFill(Side::Buy, 125, 8);
    EXPECT_EQ(account.position(), 5);
    EXPECT_EQ(account.averageEntryCents().value(), 125);
    EXPECT_EQ(account.realizedPnlCents(), -15);
}

TEST(PortfolioTest, ReopeningKeepsCumulativeProfit) {
    Portfolio account(0);
    account.applyFill(Side::Buy, 10, 2);
    account.applyFill(Side::Sell, 15, 2);
    EXPECT_FALSE(account.averageEntryCents().has_value());
    account.applyFill(Side::Sell, 30, 4);
    EXPECT_EQ(account.averageEntryCents().value(), 30);
    EXPECT_EQ(account.realizedPnlCents(), 10);
    account.applyFill(Side::Buy, 32, 4);
    EXPECT_EQ(account.realizedPnlCents(), 2);
}

TEST(PortfolioTest, IncreaseAfterReductionWeightsRemainingShares) {
    Portfolio account(0);
    account.applyFill(Side::Buy, 100, 10);
    account.applyFill(Side::Sell, 110, 8);
    account.applyFill(Side::Buy, 120, 2);
    EXPECT_EQ(account.averageEntryCents().value(), 110);
    EXPECT_EQ(account.realizedPnlCents(), 80);
}

TEST(PortfolioTest, RepeatedFractionalRoundTripsReconcileToCash) {
    Portfolio account(10000);
    for (int i = 0; i < 100; ++i) {
        account.applyFill(Side::Buy, 100, 2);
        account.applyFill(Side::Buy, 101, 1);
        account.applyFill(Side::Sell, 101, 3);
    }
    EXPECT_EQ(account.realizedPnlCents(), 200);
    EXPECT_EQ(account.cashCents(), 10200);
}

TEST(PortfolioTest, RejectionsPreserveBasisAndAccumulatedProfit) {
    Portfolio account(1000);
    account.applyFill(Side::Buy, 10, 3);
    account.applyFill(Side::Sell, 15, 1);
    expectRejected<std::invalid_argument>(account, Side::Buy, 0, 3);
    expectRejected<std::overflow_error>(account, Side::Sell, maximum, 2);
}

TEST(PortfolioTest, FlatLossCanExceedSignedCashRange) {
    Portfolio account(maximum);
    account.applyFill(Side::Buy, maximum, 1);
    account.applyFill(Side::Buy, maximum, 1);
    account.applyFill(Side::Sell, 1, 2);
    EXPECT_EQ(account.realizedPnlCents(), 2.0L - 2.0L * maximum);
    EXPECT_FALSE(account.averageEntryCents().has_value());
}

TEST(PortfolioTest, CoversOneShareFromMinimumPosition) {
    Portfolio account(0);
    account.applyFill(Side::Buy, 4, 1);
    account.applyFill(Side::Sell, 1, 1);
    account.applyFill(Side::Sell, 1, maximum);
    account.applyFill(Side::Sell, 1, 1);
    account.applyFill(Side::Buy, 2, 1);
    EXPECT_EQ(account.position(), minimum + 1);
    EXPECT_EQ(account.averageEntryCents().value(), 1);
    EXPECT_EQ(account.realizedPnlCents(), -4);
}

void checkSnapshot(const PortfolioSnapshot& s, long double equity,
                   long double realized, long double unrealized) {
    EXPECT_NEAR(s.equityCents.value(), equity, tolerance);
    EXPECT_NEAR(s.realizedPnlCents, realized, tolerance);
    EXPECT_NEAR(s.unrealizedPnlCents.value(), unrealized, tolerance);
    EXPECT_NEAR(s.totalPnlCents.value(), realized + unrealized, tolerance);
    EXPECT_NEAR(s.totalPnlCents.value(), equity - s.initialCashCents, tolerance);
    EXPECT_NEAR(s.marketValueCents.value(), equity - s.cashCents, tolerance);
}

TEST(PortfolioSnapshotTest, FlatNeedsNoMark) {
    const Portfolio account(10000);
    const auto s = account.snapshot();
    EXPECT_FALSE(s.markCents.has_value());
    EXPECT_FALSE(s.averageEntryCents.has_value());
    checkSnapshot(s, 10000, 0, 0);
}

TEST(PortfolioSnapshotTest, MissingMarkPreservesKnownBalances) {
    Portfolio account(1000);
    account.applyFill(Side::Buy, 100, 5);
    account.applyFill(Side::Sell, 110, 2);
    const auto s = account.snapshot();
    EXPECT_EQ(s.position, 3);
    EXPECT_EQ(s.cashCents, 720);
    EXPECT_EQ(s.averageEntryCents.value(), 100);
    EXPECT_EQ(s.realizedPnlCents, 20);
    EXPECT_FALSE(s.marketValueCents.has_value());
    EXPECT_FALSE(s.equityCents.has_value());
    EXPECT_FALSE(s.unrealizedPnlCents.has_value());
    EXPECT_FALSE(s.totalPnlCents.has_value());
}

TEST(PortfolioSnapshotTest, ReconcilesEachDocumentedEvent) {
    Portfolio account(100000);
    checkSnapshot(account.snapshot(1100), 100000, 0, 0);
    account.applyFill(Side::Buy, 1000, 10);
    checkSnapshot(account.snapshot(1100), 101000, 0, 1000);
    account.applyFill(Side::Buy, 1200, 10);
    checkSnapshot(account.snapshot(1100), 100000, 0, 0);
    account.applyFill(Side::Sell, 1300, 5);
    checkSnapshot(account.snapshot(1100), 101000, 1000, 0);
    account.applyFill(Side::Sell, 1200, 20);
    checkSnapshot(account.snapshot(1100), 103000, 2500, 500);
    account.applyFill(Side::Buy, 1000, 5);
    checkSnapshot(account.snapshot(), 103500, 3500, 0);
}

TEST(PortfolioSnapshotTest, LongLossWithNegativeCash) {
    Portfolio account(0);
    account.applyFill(Side::Buy, 100, 10);
    checkSnapshot(account.snapshot(95), -50, 0, -50);
}

TEST(PortfolioSnapshotTest, ShortLiabilityCanExceedProceeds) {
    Portfolio account(10);
    account.applyFill(Side::Sell, 100, 3);
    checkSnapshot(account.snapshot(120), -50, 0, -60);
}

TEST(PortfolioSnapshotTest, PreservesHalfCentMidpoint) {
    Portfolio account(1000);
    account.applyFill(Side::Buy, 100, 3);
    const auto s = account.snapshotFromQuotes(100, 101);
    EXPECT_EQ(s.markCents.value(), 100.5L);
    checkSnapshot(s, 1001.5L, 0, 1.5L);
}

TEST(PortfolioSnapshotTest, ReconcilesFractionalCostAfterPartialSale) {
    Portfolio account(1000);
    account.applyFill(Side::Buy, 100, 2);
    account.applyFill(Side::Buy, 101, 1);
    account.applyFill(Side::Sell, 101, 2);
    checkSnapshot(account.snapshot(100.5L), 1001.5L, 4.0L / 3, 1.0L / 6);
}

TEST(PortfolioSnapshotTest, MissingQuotesDoNotReuseOldMark) {
    Portfolio account(0);
    account.applyFill(Side::Sell, 10, 1);
    checkSnapshot(account.snapshotFromQuotes(8, 10), 1, 0, 1);
    EXPECT_FALSE(account.snapshotFromQuotes(8, std::nullopt).equityCents.has_value());
    EXPECT_FALSE(account.snapshotFromQuotes(std::nullopt, 10).equityCents.has_value());
    EXPECT_FALSE(account.snapshot().markCents.has_value());
}

TEST(PortfolioSnapshotTest, RejectsInvalidMarksEvenWhenFlat) {
    const Portfolio account(0);
    using Limits = std::numeric_limits<long double>;
    for (auto mark : {0.0L, -1.0L, Limits::infinity(), -Limits::infinity(),
                      Limits::quiet_NaN()}) {
        EXPECT_THROW((void)account.snapshot(mark), std::invalid_argument);
    }
}

TEST(PortfolioSnapshotTest, RejectsInvalidAndCrossedQuotes) {
    const Portfolio account(0);
    EXPECT_THROW((void)account.snapshotFromQuotes(0, 1), std::invalid_argument);
    EXPECT_THROW((void)account.snapshotFromQuotes(std::nullopt, -1), std::invalid_argument);
    EXPECT_THROW((void)account.snapshotFromQuotes(10, 10), std::invalid_argument);
    EXPECT_THROW((void)account.snapshotFromQuotes(11, 10), std::invalid_argument);
}

TEST(PortfolioSnapshotTest, MidpointAvoidsIntegerOverflow) {
    const Portfolio account(0);
    const auto s = account.snapshotFromQuotes(maximum - 2, maximum);
    EXPECT_EQ(s.markCents.value(), static_cast<long double>(maximum - 1));
}

TEST(PortfolioSnapshotTest, KeepsSmallGainOnLargeCashBalance) {
    Portfolio account(maximum);
    account.applyFill(Side::Buy, 100, 1);
    EXPECT_EQ(account.snapshot(100.25L).totalPnlCents.value(), 0.25L);
}

TEST(PortfolioSnapshotTest, RejectsNonfiniteValuationWithoutMutation) {
    Portfolio account(100);
    account.applyFill(Side::Buy, 20, 2);
    EXPECT_THROW((void)account.snapshot(std::numeric_limits<long double>::max()),
                 std::overflow_error);
    checkSnapshot(account.snapshot(21), 102, 0, 2);
}

TEST(PortfolioSnapshotTest, RetainsHistoricalSnapshotAfterLaterFills) {
    Portfolio account(1000);
    account.applyFill(Side::Buy, 100, 2);
    const auto before = account.snapshot(105);
    checkSnapshot(account.snapshot(90), 980, 0, -20);
    account.applyFill(Side::Sell, 95, 2);
    checkSnapshot(before, 1010, 0, 10);
    checkSnapshot(account.snapshot(), 990, -10, 0);
}

TEST(PortfolioSnapshotTest, ReconcilesLargeShortAtRelativeTolerance) {
    Portfolio account(0);
    account.applyFill(Side::Sell, 1, maximum);
    const auto s = account.snapshot(1.5L);
    const auto expected = -0.5L * maximum;
    const auto bound = -expected * 8 * std::numeric_limits<long double>::epsilon();
    EXPECT_NEAR(s.totalPnlCents.value(), expected, bound);
    EXPECT_NEAR(s.unrealizedPnlCents.value(), expected, bound);
    EXPECT_NEAR(s.equityCents.value(), expected, bound);
}

} // namespace
} // namespace riskbook
