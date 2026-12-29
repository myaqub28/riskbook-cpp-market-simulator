#include "riskbook/PortfolioRisk.hpp"
#include "riskbook/Portfolio.hpp"

#include <gtest/gtest.h>

#include <initializer_list>
#include <stdexcept>
#include <utility>

namespace riskbook {
namespace {

TEST(PortfolioRiskTest, EmptyHistoryHasNoCoverageOrTerminal) {
    const auto risk = summarizeRisk(EquityCurve{});
    EXPECT_EQ(risk.samples, 0U);
    EXPECT_FALSE(risk.coverage().has_value());
    EXPECT_FALSE(risk.terminal.has_value());
    EXPECT_FALSE(risk.maxima.absolute.has_value());
}

TEST(PortfolioRiskTest, UnpricedShortPreservesKnownBalances) {
    Portfolio account{100};
    account.applyFill(Side::Sell, 100, 2);
    EquityCurve curve;
    curve.append({0, account.snapshot()});
    const auto risk = summarizeRisk(curve);
    EXPECT_EQ(risk.coverage(), 0.0L);
    EXPECT_EQ(risk.terminal.value().snapshot.cashCents, 300);
    EXPECT_EQ(risk.terminal.value().snapshot.position, -2);
    EXPECT_FALSE(risk.terminal.value().snapshot.totalPnlCents.has_value());
}

TEST(PortfolioRiskTest, SeparatesClosedAndOpenEpisodesAcrossGaps) {
    Portfolio account{100};
    account.applyFill(Side::Buy, 100, 1);
    EquityCurve curve;
    curve.append({0, account.snapshot(100)});
    curve.append({1, account.snapshot(75)});
    curve.append({2, account.snapshot()});
    curve.append({3, account.snapshot(100)});
    curve.append({4, account.snapshot(200)});
    curve.append({6, account.snapshot(160)});
    curve.append({7, account.snapshot()});
    const auto risk = summarizeRisk(curve);
    EXPECT_EQ(risk.missing(), 2U);
    EXPECT_EQ(risk.coverage(), 5.0L / 7.0L);
    EXPECT_EQ(risk.completedEpisodes, 1U);
    EXPECT_EQ(risk.completedWithGaps, 1U);
    EXPECT_EQ(risk.longestCompletedSeconds, 3.0);
    EXPECT_EQ(risk.openEpisode.value().elapsedSeconds(), 2.0);
    EXPECT_EQ(risk.maxima.absolute.value().absoluteCents, 40.0L);
    EXPECT_EQ(risk.maxima.relative.value().relative, 0.25L);
    EXPECT_EQ(risk.terminal.value().timeSeconds, 7.0);
    EXPECT_FALSE(risk.terminal.value().snapshot.equityCents.has_value());
}

TEST(PortfolioRiskTest, FlatClosureMeasuresRealizedProfitWithoutQuote) {
    Portfolio account{100};
    account.applyFill(Side::Buy, 100, 1);
    account.applyFill(Side::Sell, 115, 1);
    EquityCurve curve;
    curve.append({1, account.snapshot()});
    const auto risk = summarizeRisk(curve);
    const auto& last = risk.terminal.value().snapshot;
    EXPECT_EQ(last.realizedPnlCents, 15.0L);
    EXPECT_EQ(last.totalPnlCents, 15.0L);
    EXPECT_EQ(last.equityCents, 115.0L);
    EXPECT_EQ(risk.coverage(), 1.0L);
}

TEST(PortfolioRiskTest, PartialBuyRetainsExecutionAndAccounting) {
    StrategyExperimentConfig config{};
    config.execution.parentQuantity = 50000;
    const auto risk = summarizeRisk(runEquityExperiment(config, 42, 200000000, 12));
    EXPECT_EQ(risk.seed, 42U);
    EXPECT_EQ(risk.pov.execution.unfilledQuantity > 0, true);
    for (const auto* path : {&risk.immediate, &risk.twap, &risk.pov}) {
        EXPECT_EQ(path->portfolio.samples, 14U);
        const auto& last = path->portfolio.terminal.value().snapshot;
        EXPECT_EQ(last.position, path->execution.executedQuantity);
        EXPECT_EQ(last.totalPnlCents, last.equityCents.value() - 200000000);
    }
}

TEST(PortfolioRiskTest, SellInventoryHasOppositeSignToExecutedVolume) {
    StrategyExperimentConfig config{};
    config.execution.side = Side::Sell;
    const auto risk = summarizeRisk(runEquityExperiment(config, 73, 0, 5));
    for (const auto* path : {&risk.immediate, &risk.twap, &risk.pov}) {
        EXPECT_EQ(path->portfolio.terminal.value().snapshot.position,
                  -path->execution.executedQuantity);
    }
}

TEST(PortfolioRiskTest, RejectsMisalignedSampling) {
    auto run = runEquityExperiment({}, 42, 100, 3);
    run.pov.curve.append({181, Portfolio{100}.snapshot()});
    EXPECT_THROW((void)summarizeRisk(run), std::invalid_argument);
}

TEST(PortfolioRiskTest, RejectsSubstitutedTerminalBalances) {
    auto run = runEquityExperiment({}, 42, 100, 3);
    EquityCurve replacement;
    for (std::size_t i = 0; i < run.twap.curve.size(); ++i) {
        replacement.append({run.twap.curve.at(i).timeSeconds, Portfolio{100}.snapshot()});
    }
    run.twap.curve = std::move(replacement);
    EXPECT_THROW((void)summarizeRisk(run), std::invalid_argument);
}

} // namespace
} // namespace riskbook
