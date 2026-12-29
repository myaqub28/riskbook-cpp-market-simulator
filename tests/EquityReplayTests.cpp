#include "riskbook/EquityReplay.hpp"
#include "riskbook/Drawdown.hpp"
#include "riskbook/PortfolioLedger.hpp"
#include "riskbook/StrategyExperiment.hpp"

#include <gtest/gtest.h>

#include <stdexcept>

namespace riskbook {
namespace {

constexpr std::int64_t opening = 200000000;

void checkReplay(Side side) {
    StrategyExperimentConfig config{};
    config.execution.side = side;
    auto market = config.execution.market;
    market.seed = 73;
    const auto reports = StrategyExperiment{config}.runReports(market.seed);
    for (const auto* report : {&reports.immediate, &reports.twap, &reports.pov}) {
        const auto curve = replayEquity(market, *report, opening, 12);
        EXPECT_EQ(curve.size(), 14U);
        EXPECT_EQ(curve.at(0).snapshot.equityCents, opening);
        EXPECT_EQ(curve.at(0).snapshot.position, 0);
        EXPECT_EQ(curve.at(1).timeSeconds, report->startTime);
        EXPECT_EQ(curve.at(13).timeSeconds, report->endTime);
        for (std::size_t i = 1; i < curve.size(); ++i) {
            const auto& sample = curve.at(i);
            Portfolio reference{opening};
            for (const auto& child : report->executions) {
                if (child.submissionTime <= sample.timeSeconds) {
                    for (const auto& trade : child.result.trades()) {
                        reference.applyFill(trade.takerSide, trade.price, trade.quantity);
                    }
                }
            }
            EXPECT_EQ(sample.snapshot.cashCents, reference.cashCents());
            EXPECT_EQ(sample.snapshot.position, reference.position());
        }
        const auto terminal = PortfolioLedger{opening}.applyReport(*report);
        EXPECT_EQ(curve.at(13).snapshot.equityCents, terminal.equityCents);
        EXPECT_EQ(calculateDrawdowns(curve).size(), curve.size());
    }
}

TEST(EquityReplayTest, BuyStrategiesUseOnlyFillsThroughSampleTime) {
    checkReplay(Side::Buy);
}

TEST(EquityReplayTest, SellStrategiesUseOnlyFillsThroughSampleTime) {
    checkReplay(Side::Sell);
}

TEST(EquityReplayTest, SharedGridPointsAgreeAcrossSamplingFrequencies) {
    StrategyExperimentConfig config{};
    const auto market = config.execution.market;
    const auto reports = StrategyExperiment{config}.runReports(market.seed);
    const auto coarse = replayEquity(market, reports.twap, opening, 8);
    const auto fine = replayEquity(market, reports.twap, opening, 16);
    for (std::size_t i = 0; i <= 8; ++i) {
        const auto& a = coarse.at(i + 1);
        const auto& b = fine.at(2 * i + 1);
        EXPECT_EQ(a.timeSeconds, b.timeSeconds);
        EXPECT_EQ(a.snapshot.markCents, b.snapshot.markCents);
        EXPECT_EQ(a.snapshot.equityCents, b.snapshot.equityCents);
    }
}

TEST(EquityReplayTest, PartialOrdersOnlyBookActualTrades) {
    StrategyExperimentConfig config{};
    config.execution.parentQuantity = 50000;
    const auto market = config.execution.market;
    const auto reports = StrategyExperiment{config}.runReports(market.seed);
    const auto curve = replayEquity(market, reports.pov, opening, 7);
    EXPECT_EQ(curve.at(1).snapshot.position, 0);
    const auto filled = curve.at(8).snapshot.position;
    EXPECT_EQ(filled > 0 && filled < 50000, true);
}

TEST(EquityReplayTest, RejectsZeroIntervals) {
    const auto reports = StrategyExperiment{StrategyExperimentConfig{}}.runReports(42);
    EXPECT_THROW((void)replayEquity(SimulationConfig{}, reports.immediate, opening, 0),
                 std::invalid_argument);
}

TEST(EquityReplayTest, DetectsDifferentMarketPath) {
    const auto reports = StrategyExperiment{StrategyExperimentConfig{}}.runReports(42);
    SimulationConfig market{};
    market.referencePrice *= 2;
    EXPECT_THROW((void)replayEquity(market, reports.twap, opening, 12), std::logic_error);
}

} // namespace
} // namespace riskbook
