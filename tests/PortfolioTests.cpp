#include "riskbook/Portfolio.hpp"

#include <gtest/gtest.h>

#include <cstdint>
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

} // namespace
} // namespace riskbook
