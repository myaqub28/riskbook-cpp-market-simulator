#include "riskbook/EquityObservation.hpp"
#include "riskbook/Portfolio.hpp"

#include <gtest/gtest.h>

#include <initializer_list>
#include <limits>
#include <stdexcept>
#include <type_traits>

namespace riskbook {
namespace {

static_assert(std::is_copy_constructible_v<EquityObservation>);
static_assert(!std::is_copy_assignable_v<EquityObservation>);

TEST(EquityObservationTest, AcceptsOpeningSampleWithoutMark) {
    const EquityObservation sample{0.0, Portfolio{0}.snapshot()};
    EXPECT_EQ(sample.timeSeconds, 0.0);
    EXPECT_EQ(sample.snapshot.equityCents, 0.0L);
}

TEST(EquityObservationTest, PreservesFractionalTimeAndMidpoint) {
    Portfolio account{10000};
    account.applyFill(Side::Buy, 100, 3);
    const EquityObservation sample{0.125, account.snapshotFromQuotes(100, 101)};
    EXPECT_EQ(sample.timeSeconds, 0.125);
    EXPECT_EQ(sample.snapshot.markCents, 100.5L);
    EXPECT_EQ(sample.snapshot.equityCents, 10001.5L);
}

TEST(EquityObservationTest, RetainsBalancesWithoutValuation) {
    Portfolio account{1000};
    account.applyFill(Side::Sell, 100, 2);
    const EquityObservation sample{1.0, account.snapshot()};
    EXPECT_FALSE(sample.snapshot.equityCents.has_value());
    EXPECT_EQ(sample.snapshot.cashCents, 1200);
    EXPECT_EQ(sample.snapshot.position, -2);
}

TEST(EquityObservationTest, OwnsSnapshotAcrossLaterTrades) {
    Portfolio account{1000};
    account.applyFill(Side::Buy, 100, 2);
    const EquityObservation sample{1.0, account.snapshot(105)};
    account.applyFill(Side::Sell, 110, 2);
    EXPECT_EQ(sample.snapshot.position, 2);
    EXPECT_EQ(sample.snapshot.equityCents, 1010.0L);
    EXPECT_EQ(account.cashCents(), 1020);
}

TEST(EquityObservationTest, PreservesNegativeEquity) {
    Portfolio account{0};
    account.applyFill(Side::Sell, 100, 1);
    const EquityObservation sample{2.0, account.snapshot(110)};
    EXPECT_EQ(sample.snapshot.equityCents, -10.0L);
}

TEST(EquityObservationTest, RejectsNegativeTime) {
    EXPECT_THROW(EquityObservation(-0.01, Portfolio{0}.snapshot()), std::invalid_argument);
}

TEST(EquityObservationTest, RejectsNonfiniteTime) {
    using Limits = std::numeric_limits<double>;
    const auto snapshot = Portfolio{0}.snapshot();
    EXPECT_THROW(EquityObservation(Limits::quiet_NaN(), snapshot), std::invalid_argument);
    EXPECT_THROW(EquityObservation(Limits::infinity(), snapshot), std::invalid_argument);
    EXPECT_THROW(EquityObservation(-Limits::infinity(), snapshot), std::invalid_argument);
}

TEST(EquityObservationTest, RejectsNonfiniteEquity) {
    using Limits = std::numeric_limits<long double>;
    for (const auto value : {Limits::quiet_NaN(), Limits::infinity(), -Limits::infinity()}) {
        const PortfolioSnapshot invalid{0, 0, 0, {}, 0, {}, 0, value, 0, 0};
        EXPECT_THROW(EquityObservation(0.0, invalid), std::invalid_argument);
    }
}

} // namespace
} // namespace riskbook
