#include "riskbook/EquityCurve.hpp"
#include "riskbook/Portfolio.hpp"

#include <gtest/gtest.h>

#include <stdexcept>

namespace riskbook {
namespace {

TEST(EquityCurveTest, StartsEmpty) {
    const EquityCurve curve;
    EXPECT_EQ(curve.empty(), true);
    EXPECT_EQ(curve.size(), 0U);
    EXPECT_EQ(curve.measurableCount(), 0U);
    EXPECT_EQ(curve.missingCount(), 0U);
    EXPECT_THROW((void)curve.at(0), std::out_of_range);
}

TEST(EquityCurveTest, KeepsIrregularSamplesInOrder) {
    EquityCurve curve;
    Portfolio account{1000};
    curve.append({0.0, account.snapshot()});
    account.applyFill(Side::Buy, 100, 3);
    curve.append({0.125, account.snapshot(100.5L)});
    curve.append({9.0, account.snapshot(90)});
    EXPECT_EQ(curve.size(), 3U);
    EXPECT_EQ(curve.at(0).snapshot.position, 0);
    EXPECT_EQ(curve.at(1).timeSeconds, 0.125);
    EXPECT_EQ(curve.at(1).snapshot.equityCents, 1001.5L);
    EXPECT_EQ(curve.at(2).snapshot.equityCents, 970.0L);
    EXPECT_THROW((void)curve.at(3), std::out_of_range);
}

TEST(EquityCurveTest, PreservesGapsWithoutCarryingMarksForward) {
    EquityCurve curve;
    Portfolio account{0};
    account.applyFill(Side::Sell, 100, 1);
    curve.append({1, account.snapshot()});
    curve.append({2, account.snapshot(110)});
    curve.append({3, account.snapshot()});
    curve.append({4, account.snapshot(100)});
    EXPECT_EQ(curve.measurableCount(), 2U);
    EXPECT_EQ(curve.missingCount(), 2U);
    EXPECT_EQ(curve.at(1).snapshot.equityCents, -10.0L);
    EXPECT_FALSE(curve.at(2).snapshot.equityCents.has_value());
    EXPECT_EQ(curve.at(3).snapshot.equityCents, 0.0L);
}

TEST(EquityCurveTest, RejectsDuplicateTimeIncludingMissingSamples) {
    EquityCurve curve;
    Portfolio account{1000};
    account.applyFill(Side::Buy, 100, 1);
    curve.append({1, account.snapshot()});
    EXPECT_THROW(curve.append({1, account.snapshot(110)}), std::invalid_argument);
    EXPECT_EQ(curve.size(), 1U);
    EXPECT_EQ(curve.missingCount(), 1U);
    EXPECT_EQ(curve.measurableCount(), 0U);
}

TEST(EquityCurveTest, RejectsEarlierTimeAndAllowsNextValidSample) {
    EquityCurve curve;
    const auto snapshot = Portfolio{100}.snapshot();
    curve.append({2, snapshot});
    EXPECT_THROW(curve.append({1, snapshot}), std::invalid_argument);
    curve.append({3, snapshot});
    EXPECT_EQ(curve.size(), 2U);
    EXPECT_EQ(curve.at(0).timeSeconds, 2.0);
    EXPECT_EQ(curve.at(1).timeSeconds, 3.0);
}

TEST(EquityCurveTest, RejectsChangedOpeningCapitalAtomically) {
    EquityCurve curve;
    const auto snapshot = Portfolio{100}.snapshot();
    curve.append({0, snapshot});
    EXPECT_THROW(curve.append({1, Portfolio{101}.snapshot()}), std::invalid_argument);
    EXPECT_EQ(curve.measurableCount(), 1U);
    curve.append({1, snapshot});
    EXPECT_EQ(curve.size(), 2U);
    EXPECT_EQ(curve.at(1).snapshot.initialCashCents, 100);
}

TEST(EquityCurveTest, KeepsReferencesStableAcrossGrowth) {
    EquityCurve curve;
    const auto snapshot = Portfolio{100}.snapshot();
    curve.append({0, snapshot});
    const auto* first = &curve.at(0);
    for (int i = 1; i <= 1024; ++i) {
        curve.append({static_cast<double>(i), snapshot});
    }
    EXPECT_EQ(first, &curve.at(0));
    EXPECT_EQ(curve.measurableCount(), 1025U);
}

TEST(EquityCurveTest, IndependentHistoriesCanShareTimestamps) {
    EquityCurve first;
    EquityCurve second;
    first.append({0, Portfolio{100}.snapshot()});
    second.append({0, Portfolio{200}.snapshot()});
    EXPECT_EQ(first.at(0).snapshot.equityCents, 100.0L);
    EXPECT_EQ(second.at(0).snapshot.equityCents, 200.0L);
}

} // namespace
} // namespace riskbook
