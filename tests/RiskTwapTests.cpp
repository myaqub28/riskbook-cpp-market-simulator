#include "riskbook/TwapExecutor.hpp"
#include "riskbook/PortfolioLedger.hpp"

#include <gtest/gtest.h>

#include <limits>

namespace riskbook {
namespace {

SimulationConfig twapDepth(Side maker = Side::Sell) {
    SimulationConfig config;
    config.referencePrice = 100;
    config.maxPriceOffset = 0;
    config.minQuantity = config.maxQuantity = 5;
    config.buyProbability = maker == Side::Buy ? 1.0 : 0.0;
    config.marketOrderProbability = config.cancellationProbability = 0;
    return config;
}

constexpr ParentOrder buyTwenty{10, Side::Buy, 20};

void compareTwapPaths(std::size_t slices, Side side) {
    SimulationConfig config;
    MarketSimulator baseline{config};
    MarketSimulator checked{config};
    const ParentOrder parent{11, side, 200};
    const TwapExecutor executor{TwapStrategy{2.0, slices}};
    const auto expected = executor.execute(baseline, parent, 2.0);
    PortfolioLedger ledger{5000000};
    const auto result = executor.executeWithRisk(
        checked, parent, 2.0, ledger.portfolio(), PreTradeRiskManager{{}});
    EXPECT_FALSE(result.rejection.has_value());
    ASSERT_TRUE(result.report.has_value());
    ASSERT_TRUE(result.terminal.has_value());
    const auto& actual = *result.report;
    EXPECT_EQ(actual.parent, expected.parent);
    EXPECT_EQ(actual.startTime, expected.startTime);
    EXPECT_EQ(actual.endTime, expected.endTime);
    EXPECT_EQ(actual.arrivalBid, expected.arrivalBid);
    EXPECT_EQ(actual.arrivalAsk, expected.arrivalAsk);
    EXPECT_EQ(actual.terminalBid, expected.terminalBid);
    EXPECT_EQ(actual.terminalAsk, expected.terminalAsk);
    EXPECT_EQ(actual.externalTradedVolume, expected.externalTradedVolume);
    ASSERT_EQ(actual.executions.size(), expected.executions.size());
    for (std::size_t i = 0; i < actual.executions.size(); ++i) {
        const auto& a = actual.executions[i];
        const auto& b = expected.executions[i];
        EXPECT_EQ(a.scheduledOrder, b.scheduledOrder);
        EXPECT_EQ(a.submissionTime, b.submissionTime);
        EXPECT_EQ(a.result.order().id, b.result.order().id);
        EXPECT_EQ(a.result.trades(), b.result.trades());
        EXPECT_EQ(a.unfilledQuantity(), b.unfilledQuantity());
    }
    EXPECT_EQ(checked.stats(), baseline.stats());
    EXPECT_EQ(checked.step(), baseline.step());
    const auto replay = ledger.applyReport(actual);
    EXPECT_EQ(replay.cashCents, result.terminal->cashCents);
    EXPECT_EQ(replay.position, result.terminal->position);
    EXPECT_EQ(replay.equityCents, result.terminal->equityCents);
    EXPECT_EQ(replay.totalPnlCents, result.terminal->totalPnlCents);
}

TEST(RiskTwapTest, UnrestrictedImmediateMatchesBothSides) {
    compareTwapPaths(1, Side::Buy);
    compareTwapPaths(1, Side::Sell);
}

TEST(RiskTwapTest, UnrestrictedTwapMatchesBothSides) {
    compareTwapPaths(4, Side::Buy);
    compareTwapPaths(4, Side::Sell);
}

TEST(RiskTwapTest, ParentDenialStopsAtArrivalWithoutReport) {
    MarketSimulator sim{twapDepth()};
    RiskLimits limits;
    limits.maxParentQuantity = 19;
    const TwapExecutor executor{TwapStrategy{4, 4}};
    const auto result = executor.executeWithRisk(
        sim, buyTwenty, 1, Portfolio{0}, PreTradeRiskManager{limits});
    EXPECT_FALSE(result.report.has_value());
    EXPECT_FALSE(result.terminal.has_value());
    ASSERT_TRUE(result.rejection.has_value());
    EXPECT_FALSE(result.rejection->childAttempt().has_value());
    EXPECT_EQ(sim.currentTime(), 1.0);
}

TEST(RiskTwapTest, FirstChildDenialProducesEmptyReport) {
    MarketSimulator sim{twapDepth()};
    RiskLimits limits;
    limits.maxChildQuantity = 4;
    const TwapExecutor executor{TwapStrategy{4, 4}};
    const auto result = executor.executeWithRisk(
        sim, buyTwenty, 1, Portfolio{0}, PreTradeRiskManager{limits});
    ASSERT_TRUE(result.report.has_value());
    EXPECT_TRUE(result.report->executions.empty());
    ASSERT_TRUE(result.rejection.has_value());
    EXPECT_EQ(result.rejection->childAttempt(), 0U);
    EXPECT_EQ(sim.currentTime(), 5.0);
}

TEST(RiskTwapTest, CashExhaustionPreservesTwoSlicesAndLedgerReplay) {
    MarketSimulator sim{twapDepth()};
    RiskLimits limits;
    limits.enforceCashBuyingPower = true;
    PortfolioLedger ledger{1000};
    const TwapExecutor executor{TwapStrategy{4, 4}};
    const auto result = executor.executeWithRisk(
        sim, buyTwenty, 1, ledger.portfolio(), PreTradeRiskManager{limits});
    ASSERT_TRUE(result.report.has_value());
    ASSERT_TRUE(result.terminal.has_value());
    ASSERT_TRUE(result.rejection.has_value());
    EXPECT_EQ(result.rejection->childAttempt(), 2U);
    ASSERT_TRUE(result.rejection->rejection().has_value());
    EXPECT_EQ(result.rejection->rejection()->reason, RiskRejectionReason::InsufficientCash);
    EXPECT_EQ(result.report->executions.size(), 2U);
    EXPECT_EQ(sim.currentTime(), 5.0);
    EXPECT_EQ(ledger.portfolio().position(), 0);
    const auto replay = ledger.applyReport(*result.report);
    EXPECT_EQ(replay.position, 10);
    EXPECT_EQ(replay.cashCents, 0);
    EXPECT_EQ(result.terminal->position, replay.position);
    EXPECT_EQ(result.terminal->cashCents, replay.cashCents);
}

TEST(RiskTwapTest, ImmediatePartialFillUsesOnlyAvailableCash) {
    MarketSimulator sim{twapDepth()};
    sim.run(1);
    RiskLimits limits;
    limits.enforceCashBuyingPower = true;
    const TwapExecutor executor{TwapStrategy{1, 1}};
    const auto result = executor.executeWithRisk(
        sim, buyTwenty, 0, Portfolio{500}, PreTradeRiskManager{limits});
    EXPECT_FALSE(result.rejection.has_value());
    ASSERT_TRUE(result.report.has_value());
    ASSERT_EQ(result.report->executions.size(), 1U);
    EXPECT_EQ(result.report->executions.front().unfilledQuantity(), 15);
    ASSERT_TRUE(result.terminal.has_value());
    EXPECT_EQ(result.terminal->cashCents, 0);
    EXPECT_EQ(result.terminal->position, 5);
}

TEST(RiskTwapTest, ImmediateShortBanRejectsBeforeMatching) {
    MarketSimulator sim{twapDepth(Side::Buy)};
    RiskLimits limits;
    limits.allowShortSelling = false;
    const TwapExecutor executor{TwapStrategy{1, 1}};
    const auto result = executor.executeWithRisk(
        sim, {1, Side::Sell, 5}, 1, Portfolio{0}, PreTradeRiskManager{limits});
    ASSERT_TRUE(result.rejection.has_value());
    ASSERT_TRUE(result.rejection->rejection().has_value());
    EXPECT_EQ(result.rejection->rejection()->reason, RiskRejectionReason::ShortSellingDisabled);
    EXPECT_FALSE(result.report.has_value());
}

TEST(RiskTwapTest, OneSidedArrivalCannotSupportExposureLimit) {
    MarketSimulator sim{twapDepth()};
    RiskLimits limits;
    limits.maxGrossExposureCents = 3000;
    const TwapExecutor executor{TwapStrategy{4, 4}};
    const auto result = executor.executeWithRisk(
        sim, buyTwenty, 1, Portfolio{0}, PreTradeRiskManager{limits});
    ASSERT_TRUE(result.rejection.has_value());
    ASSERT_TRUE(result.rejection->rejection().has_value());
    EXPECT_EQ(result.rejection->rejection()->reason, RiskRejectionReason::MissingRiskPrice);
}

TEST(RiskTwapTest, ExposureMarkRoundsUpWithoutOverflow) {
    constexpr Price high = std::numeric_limits<Price>::max();
    EXPECT_EQ(exposureMarkCents(high - 1, high), high);
    EXPECT_EQ(exposureMarkCents(100, 102), 101);
    EXPECT_FALSE(exposureMarkCents(101, 101).has_value());
    EXPECT_FALSE(exposureMarkCents(102, 101).has_value());
}

TEST(RiskTwapTest, ChangedBookStopsNextSliceWhenMarkDisappears) {
    SimulationConfig config;
    config.marketOrderProbability = config.cancellationProbability = 0;
    config.minQuantity = config.maxQuantity = 1;
    config.maxPriceOffset = 10;
    MarketSimulator sim{config};
    sim.run(100);
    ASSERT_TRUE(sim.orderBook().bestBid().has_value());
    ASSERT_TRUE(sim.orderBook().bestAsk().has_value());
    const auto next = sim.peekNextEvent();
    const double window = (next.timestamp - sim.currentTime()) / 2;
    RiskLimits limits;
    limits.maxGrossExposureCents = 10000000;
    const TwapExecutor executor{TwapStrategy{window, 2}};
    const auto result = executor.executeWithRisk(
        sim, {12, Side::Buy, 200}, 0, Portfolio{0}, PreTradeRiskManager{limits});
    ASSERT_TRUE(result.report.has_value());
    ASSERT_EQ(result.report->executions.size(), 1U);
    ASSERT_TRUE(result.rejection.has_value());
    EXPECT_EQ(result.rejection->childAttempt(), 1U);
    ASSERT_TRUE(result.rejection->rejection().has_value());
    EXPECT_EQ(result.rejection->rejection()->reason, RiskRejectionReason::MissingRiskPrice);
}

} // namespace
} // namespace riskbook
