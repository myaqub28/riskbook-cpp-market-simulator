#include "riskbook/EquityExperiment.hpp"
#include "riskbook/PortfolioLedger.hpp"

#include <gtest/gtest.h>

#include <initializer_list>
#include <stdexcept>

namespace riskbook {
namespace {

constexpr std::int64_t capital = 200000000;

TEST(EquityExperimentTest, MatchesClockAndKeepsIndependentOpeningFills) {
    const auto result = runEquityExperiment({}, 73, capital, 12);
    EXPECT_EQ(result.seed, 73U);
    for (const auto* path : {&result.immediate, &result.twap, &result.pov}) {
        EXPECT_EQ(path->curve.size(), 14U);
        EXPECT_EQ(path->curve.at(0).snapshot.cashCents, capital);
        EXPECT_EQ(path->curve.at(0).snapshot.position, 0);
        for (std::size_t i = 0; i <= 12; ++i) {
            EXPECT_EQ(path->curve.at(i + 1).timeSeconds, 60.0 + 10.0 * i);
        }
    }
    EXPECT_EQ(result.immediate.curve.at(1).snapshot.position, 10000);
    EXPECT_EQ(result.twap.curve.at(1).snapshot.position > 0, true);
    EXPECT_EQ(result.twap.curve.at(1).snapshot.position < 10000, true);
    EXPECT_EQ(result.pov.curve.at(1).snapshot.position, 0);
}

TEST(EquityExperimentTest, ExplicitSeedReproducesOriginalReports) {
    StrategyExperimentConfig config{};
    config.execution.market.seed = 99;
    const auto expected = StrategyExperiment{config}.runReports(17);
    const auto result = runEquityExperiment(config, 17, capital, 5);
    const auto compare = [](const StrategyEquity& path, const ExecutionReport& original) {
        EXPECT_EQ(path.report.executions.size(), original.executions.size());
        EXPECT_EQ(path.report.externalTradedVolume, original.externalTradedVolume);
        for (std::size_t i = 0; i < original.executions.size(); ++i) {
            const auto& child = path.report.executions.at(i);
            EXPECT_EQ(child.submissionTime, original.executions[i].submissionTime);
            EXPECT_EQ(child.result.trades(), original.executions[i].result.trades());
        }
    };
    compare(result.immediate, expected.immediate);
    compare(result.twap, expected.twap);
    compare(result.pov, expected.pov);
    EXPECT_EQ(config.execution.market.seed, 99U);
}

TEST(EquityExperimentTest, SellSideReconcilesWithSeparateLedgers) {
    StrategyExperimentConfig config{};
    config.execution.side = Side::Sell;
    config.execution.parentQuantity = 50000;
    const auto result = runEquityExperiment(config, 42, capital, 7);
    for (const auto* path : {&result.immediate, &result.twap, &result.pov}) {
        const auto expected = PortfolioLedger{capital}.applyReport(path->report);
        const auto& last = path->curve.at(8).snapshot;
        EXPECT_EQ(last.position < 0, true);
        EXPECT_EQ(last.cashCents, expected.cashCents);
        EXPECT_EQ(last.position, expected.position);
        EXPECT_EQ(last.equityCents, expected.equityCents);
    }
    EXPECT_EQ(result.pov.curve.at(8).snapshot.position > -50000, true);
}

TEST(EquityExperimentTest, RepeatedSeedPreservesAllSampledMarksAndBalances) {
    const auto first = runEquityExperiment({}, 42, 0, 9);
    const auto second = runEquityExperiment({}, 42, 0, 9);
    const auto compare = [](const EquityCurve& a, const EquityCurve& b) {
        EXPECT_EQ(a.size(), b.size());
        for (std::size_t i = 0; i < a.size(); ++i) {
            const auto& x = a.at(i).snapshot;
            const auto& y = b.at(i).snapshot;
            EXPECT_EQ(x.markCents, y.markCents);
            EXPECT_EQ(x.cashCents, y.cashCents);
            EXPECT_EQ(x.position, y.position);
            EXPECT_EQ(x.equityCents, y.equityCents);
        }
    };
    compare(first.immediate.curve, second.immediate.curve);
    compare(first.twap.curve, second.twap.curve);
    compare(first.pov.curve, second.pov.curve);
}

TEST(EquityExperimentTest, ZeroWarmupUsesSingleTimeZeroSample) {
    StrategyExperimentConfig config{};
    config.execution.warmupSeconds = 0;
    const auto result = runEquityExperiment(config, 42, capital, 4);
    for (const auto* path : {&result.immediate, &result.twap, &result.pov}) {
        EXPECT_EQ(path->curve.size(), 5U);
        EXPECT_EQ(path->curve.at(0).timeSeconds, 0.0);
        EXPECT_EQ(path->curve.at(4).timeSeconds, 120.0);
    }
}

TEST(EquityExperimentTest, RejectsInvalidExperimentInputs) {
    EXPECT_THROW((void)runEquityExperiment({}, 42, -1, 10), std::invalid_argument);
    EXPECT_THROW((void)runEquityExperiment({}, 42, capital, 0), std::invalid_argument);
    StrategyExperimentConfig config{};
    config.participationBps = 0;
    EXPECT_THROW((void)runEquityExperiment(config, 42, capital, 1), std::invalid_argument);
}

} // namespace
} // namespace riskbook
