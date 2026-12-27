#include "riskbook/Drawdown.hpp"
#include "riskbook/Portfolio.hpp"

#include <gtest/gtest.h>

#include <initializer_list>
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

TEST(DrawdownTest, SeparatesCashAndRelativeMaxima) {
    Portfolio account{10000};
    account.applyFill(Side::Buy, 10000, 1);
    EquityCurve curve;
    curve.append({0, account.snapshot(10000)});
    curve.append({5, account.snapshot(12000)});
    curve.append({8, account.snapshot(12000)});
    curve.append({12, account.snapshot(9000)});
    curve.append({15, account.snapshot()});
    curve.append({20, account.snapshot(12000)});
    curve.append({25, account.snapshot(20000)});
    curve.append({30, account.snapshot(16000)});
    const auto maxima = maximumDrawdowns(curve);
    const auto& cash = maxima.absolute.value();
    const auto& ratio = maxima.relative.value();
    EXPECT_EQ(cash.absoluteCents, 4000.0L);
    EXPECT_EQ(cash.peak.value().timeSeconds, 25.0);
    EXPECT_EQ(cash.timeSeconds, 30.0);
    EXPECT_EQ(ratio.relative, 0.25L);
    EXPECT_EQ(ratio.peak.value().timeSeconds, 8.0);
    EXPECT_EQ(ratio.timeSeconds, 12.0);
    const auto points = calculateDrawdowns(curve);
    EXPECT_FALSE(points.at(4).relative.has_value());
    EXPECT_EQ(points.at(7).relative, 0.20L);
}

TEST(DrawdownTest, EmptyAndUnpricedCurvesHaveNoMaxima) {
    EquityCurve curve;
    const auto empty = maximumDrawdowns(curve);
    EXPECT_FALSE(empty.absolute.has_value());
    EXPECT_FALSE(empty.relative.has_value());
    Portfolio account{0};
    account.applyFill(Side::Buy, 10, 1);
    curve.append({0, account.snapshot()});
    const auto missing = maximumDrawdowns(curve);
    EXPECT_FALSE(missing.absolute.has_value());
    EXPECT_FALSE(missing.relative.has_value());
}

TEST(DrawdownTest, NonpositivePeaksAllowOnlyCashMaxima) {
    Portfolio account{0};
    account.applyFill(Side::Sell, 100, 1);
    EquityCurve curve;
    curve.append({0, account.snapshot(110)});
    curve.append({1, account.snapshot(100)});
    curve.append({2, account.snapshot(120)});
    const auto maxima = maximumDrawdowns(curve);
    EXPECT_EQ(maxima.absolute.value().absoluteCents, 20.0L);
    EXPECT_FALSE(maxima.relative.has_value());
    curve.append({3, account.snapshot(90)});
    const auto updated = maximumDrawdowns(curve);
    EXPECT_EQ(updated.relative.value().relative, 0.0L);
    EXPECT_EQ(updated.relative.value().timeSeconds, 3.0);
    EXPECT_EQ(updated.absolute.value().timeSeconds, 2.0);
}

TEST(DrawdownTest, AllowsRelativeLossAboveOne) {
    Portfolio account{100};
    EquityCurve curve;
    curve.append({0, account.snapshot()});
    account.applyFill(Side::Sell, 100, 1);
    curve.append({1, account.snapshot(200)});
    curve.append({2, account.snapshot(250)});
    const auto points = calculateDrawdowns(curve);
    EXPECT_EQ(points.at(1).relative, 1.0L);
    EXPECT_EQ(points.at(2).relative, 1.5L);
    const auto maxima = maximumDrawdowns(curve);
    EXPECT_EQ(maxima.relative.value().relative, 1.5L);
}

TEST(DrawdownTest, EqualLossesRetainFirstTroughAndPeak) {
    Portfolio account{100};
    account.applyFill(Side::Buy, 100, 1);
    EquityCurve curve;
    curve.append({0, account.snapshot(100)});
    curve.append({1, account.snapshot(75)});
    curve.append({2, account.snapshot(100)});
    curve.append({3, account.snapshot(75)});
    const auto maxima = maximumDrawdowns(curve);
    EXPECT_EQ(maxima.absolute.value().timeSeconds, 1.0);
    EXPECT_EQ(maxima.relative.value().timeSeconds, 1.0);
    EXPECT_EQ(maxima.relative.value().peak.value().timeSeconds, 0.0);
}

TEST(DrawdownTest, RisingEquityHasMeasurableZeroMaxima) {
    Portfolio account{100};
    account.applyFill(Side::Buy, 100, 1);
    EquityCurve curve;
    curve.append({1, account.snapshot(100)});
    curve.append({2, account.snapshot(110)});
    const auto maxima = maximumDrawdowns(curve);
    EXPECT_EQ(maxima.absolute.value().absoluteCents, 0.0L);
    EXPECT_EQ(maxima.relative.value().relative, 0.0L);
    EXPECT_EQ(maxima.relative.value().timeSeconds, 1.0);
}

TEST(DrawdownTest, UsesUnroundedFractionalPeak) {
    Portfolio account{1};
    account.applyFill(Side::Buy, 1, 1);
    EquityCurve curve;
    curve.append({0, account.snapshot(0.5L)});
    curve.append({1, account.snapshot()});
    curve.append({2, account.snapshot(0.125L)});
    const auto maxima = maximumDrawdowns(curve);
    EXPECT_EQ(maxima.relative.value().relative, 0.75L);
    EXPECT_EQ(maxima.absolute.value().absoluteCents, 0.375L);
}

TEST(DrawdownTest, RejectsRelativeOverflowInBothCalculations) {
    const auto tiny = std::numeric_limits<long double>::min();
    EquityCurve curve;
    curve.append({0, PortfolioSnapshot{0, 0, 1, 1, 0, tiny, tiny, tiny, tiny, tiny}});
    curve.append({1, PortfolioSnapshot{0, 0, -1, 1, 0, 10, -10, -10, -10, -10}});
    EXPECT_THROW((void)calculateDrawdowns(curve), std::overflow_error);
    EXPECT_THROW((void)maximumDrawdowns(curve), std::overflow_error);
    EXPECT_EQ(curve.size(), 2U);
}

EquityCurve episodeCurve(std::initializer_list<std::optional<long double>> marks) {
    Portfolio account{100};
    account.applyFill(Side::Buy, 100, 1);
    EquityCurve curve;
    double time = 0;
    for (const auto mark : marks) {
        curve.append({time, account.snapshot(mark)});
        time += 1.0;
    }
    return curve;
}

TEST(DrawdownTest, WorkedExampleSeparatesCompletedAndOpenDurations) {
    Portfolio account{10000};
    account.applyFill(Side::Buy, 10000, 1);
    EquityCurve curve;
    const double times[]{0, 5, 8, 12, 15, 20, 25, 30};
    const std::optional<long double> marks[]{10000, 12000, 12000, 9000, {}, 12000, 20000, 16000};
    for (std::size_t i = 0; i < 8; ++i) {
        curve.append({times[i], account.snapshot(marks[i])});
    }
    const auto history = drawdownEpisodes(curve);
    EXPECT_EQ(history.completed.size(), 1U);
    const auto& first = history.completed.at(0);
    EXPECT_EQ(first.peak.timeSeconds, 8.0);
    EXPECT_EQ(first.firstUnderwaterSeconds, 12.0);
    EXPECT_EQ(first.peakToTroughSeconds(), 4.0);
    EXPECT_EQ(first.troughToRecoverySeconds(), 8.0);
    EXPECT_EQ(first.recoverySeconds, 20.0);
    EXPECT_EQ(first.hasMissingSamples, true);
    EXPECT_EQ(history.longestCompletedSeconds, 12.0);
    EXPECT_EQ(history.open.value().elapsedSeconds(), 5.0);
    EXPECT_FALSE(history.open.value().recoverySeconds.has_value());
    EXPECT_FALSE(history.open.value().hasMissingSamples);
}

TEST(DrawdownTest, EmptyAndRisingPathsHaveNoEpisodes) {
    const auto empty = drawdownEpisodes(EquityCurve{});
    EXPECT_EQ(empty.completed.size(), 0U);
    EXPECT_FALSE(empty.open.has_value());
    const auto rising = drawdownEpisodes(episodeCurve({{}, 10, 10, 20, {}}));
    EXPECT_EQ(rising.completed.size(), 0U);
    EXPECT_FALSE(rising.open.has_value());
    EXPECT_FALSE(rising.longestCompletedSeconds.has_value());
}

TEST(DrawdownTest, FirstTiedTroughWinsAfterDeeperLoss) {
    const auto history = drawdownEpisodes(episodeCurve({100, 90, 70, 70, 80, 100}));
    const auto& episode = history.completed.at(0);
    EXPECT_EQ(episode.troughSeconds, 2.0);
    EXPECT_EQ(episode.troughEquityCents, 70.0L);
    EXPECT_EQ(episode.troughToRecoverySeconds(), 3.0);
}

TEST(DrawdownTest, OvershootClosesAndEstablishesNewPeak) {
    const auto history = drawdownEpisodes(episodeCurve({100, 80, 120, 110, 100, 120}));
    EXPECT_EQ(history.completed.size(), 2U);
    EXPECT_EQ(history.completed.at(0).peak.equityCents, 100.0L);
    EXPECT_EQ(history.completed.at(0).recoverySeconds, 2.0);
    EXPECT_EQ(history.completed.at(1).peak.equityCents, 120.0L);
    EXPECT_EQ(history.completed.at(1).peak.timeSeconds, 2.0);
    EXPECT_EQ(history.longestCompletedSeconds, 3.0);
}

TEST(DrawdownTest, TrailingGapsDoNotExtendOpenAge) {
    const auto history = drawdownEpisodes(episodeCurve({100, 80, 90, {}, {}}));
    EXPECT_EQ(history.open.value().elapsedSeconds(), 2.0);
    EXPECT_EQ(history.open.value().hasMissingSamples, true);
    EXPECT_FALSE(history.open.value().troughToRecoverySeconds().has_value());
    EXPECT_FALSE(history.longestCompletedSeconds.has_value());
}

TEST(DrawdownTest, GapBeforeFirstObservedLossIsFlagged) {
    const auto history = drawdownEpisodes(episodeCurve({100, {}, 90, 100, 80}));
    EXPECT_EQ(history.completed.at(0).hasMissingSamples, true);
    EXPECT_EQ(history.completed.at(0).firstUnderwaterSeconds, 2.0);
    EXPECT_FALSE(history.open.value().hasMissingSamples);
}

TEST(DrawdownTest, LongOpenEpisodeDoesNotReplaceCompletedRecord) {
    const auto history = drawdownEpisodes(episodeCurve({100, 90, 100, 90, 80, 70, 80}));
    EXPECT_EQ(history.longestCompletedSeconds, 2.0);
    EXPECT_EQ(history.open.value().elapsedSeconds(), 4.0);
}

TEST(DrawdownTest, NegativePeakCanRecoverAtFractionalTime) {
    Portfolio account{0};
    account.applyFill(Side::Sell, 100, 1);
    EquityCurve curve;
    curve.append({0.25, account.snapshot(110)});
    curve.append({0.75, account.snapshot(120)});
    curve.append({1.5, account.snapshot(110)});
    const auto history = drawdownEpisodes(curve);
    EXPECT_EQ(history.completed.at(0).peak.equityCents, -10.0L);
    EXPECT_EQ(history.completed.at(0).peakToTroughSeconds(), 0.5);
    EXPECT_EQ(history.longestCompletedSeconds, 1.25);
}

} // namespace
} // namespace riskbook
