#include "riskbook/Drawdown.hpp"
#include "riskbook/Portfolio.hpp"

#include <gtest/gtest.h>

#include <limits>
#include <optional>
#include <stdexcept>

namespace riskbook {
namespace {

TEST(DrawdownTest, EmptyCurveHasNoPoints) {
    EXPECT_EQ(calculateDrawdowns(EquityCurve{}).size(), 0U);
}

TEST(DrawdownTest, MatchesWorkedExampleAtEverySample) {
    Portfolio account{10000};
    account.applyFill(Side::Buy, 10000, 1);
    EquityCurve curve;
    const double times[]{0, 5, 8, 12, 15, 20, 25, 30};
    const std::optional<long double> marks[]{10000, 12000, 12000, 9000, {}, 12000, 20000, 16000};
    const long double highs[]{10000, 12000, 12000, 12000, 12000, 12000, 20000, 20000};
    const double peakTimes[]{0, 5, 8, 8, 8, 20, 25, 25};
    const std::optional<long double> drops[]{0, 0, 0, 3000, {}, 0, 0, 4000};
    for (std::size_t i = 0; i < 8; ++i) {
        curve.append({times[i], account.snapshot(marks[i])});
        const auto points = calculateDrawdowns(curve);
        EXPECT_EQ(points.size(), i + 1);
        for (std::size_t j = 0; j <= i; ++j) {
            const auto& point = points.at(j);
            EXPECT_EQ(point.timeSeconds, times[j]);
            EXPECT_EQ(point.peak.value().equityCents, highs[j]);
            EXPECT_EQ(point.peak.value().timeSeconds, peakTimes[j]);
            EXPECT_EQ(point.absoluteCents, drops[j]);
        }
    }
}

TEST(DrawdownTest, MissingOpeningMarkDoesNotInventPeak) {
    Portfolio account{1000};
    account.applyFill(Side::Buy, 100, 1);
    EquityCurve curve;
    curve.append({1, account.snapshot()});
    curve.append({2, account.snapshot(90)});
    const auto points = calculateDrawdowns(curve);
    EXPECT_FALSE(points.at(0).peak.has_value());
    EXPECT_FALSE(points.at(0).absoluteCents.has_value());
    EXPECT_EQ(points.at(1).peak.value().equityCents, 990.0L);
    EXPECT_EQ(points.at(1).absoluteCents, 0.0L);
}

TEST(DrawdownTest, EntirelyUnpricedHistoryHasNoPeak) {
    Portfolio account{10};
    account.applyFill(Side::Sell, 10, 1);
    EquityCurve curve;
    curve.append({0, account.snapshot()});
    curve.append({1, account.snapshot()});
    const auto points = calculateDrawdowns(curve);
    EXPECT_FALSE(points.at(1).peak.has_value());
    EXPECT_FALSE(points.at(1).absoluteCents.has_value());
}

TEST(DrawdownTest, PreservesFractionalCents) {
    Portfolio account{100};
    account.applyFill(Side::Buy, 100, 1);
    EquityCurve curve;
    curve.append({0.25, account.snapshot(100.5L)});
    curve.append({0.5, account.snapshot(99.25L)});
    EXPECT_EQ(calculateDrawdowns(curve).at(1).absoluteCents, 1.25L);
}

TEST(DrawdownTest, NegativePeakStillMeasuresLoss) {
    Portfolio account{0};
    account.applyFill(Side::Sell, 100, 1);
    EquityCurve curve;
    curve.append({1, account.snapshot(110)});
    curve.append({2, account.snapshot(130)});
    const auto points = calculateDrawdowns(curve);
    EXPECT_EQ(points.at(1).peak.value().equityCents, -10.0L);
    EXPECT_EQ(points.at(1).absoluteCents, 20.0L);
}

TEST(DrawdownTest, ZeroEquityIsMeasurable) {
    Portfolio account{100};
    EquityCurve curve;
    curve.append({0, account.snapshot()});
    account.applyFill(Side::Sell, 100, 1);
    curve.append({1, account.snapshot(200)});
    curve.append({2, account.snapshot(250)});
    const auto points = calculateDrawdowns(curve);
    EXPECT_EQ(points.at(1).absoluteCents, 100.0L);
    EXPECT_EQ(points.at(2).absoluteCents, 150.0L);
}

TEST(DrawdownTest, RejectsOverflowWithoutChangingHistory) {
    const auto limit = std::numeric_limits<long double>::max();
    EquityCurve curve;
    curve.append({0, PortfolioSnapshot{0, 0, 1, 1, 0, limit, limit, limit, limit, limit}});
    curve.append({1, PortfolioSnapshot{0, 0, -1, 1, 0, limit, -limit, -limit, -limit, -limit}});
    EXPECT_THROW((void)calculateDrawdowns(curve), std::overflow_error);
    EXPECT_EQ(curve.size(), 2U);
    EXPECT_EQ(curve.at(1).snapshot.equityCents, -limit);
}

} // namespace
} // namespace riskbook
