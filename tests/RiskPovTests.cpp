#include "riskbook/PovExecutor.hpp"
#include "riskbook/PortfolioLedger.hpp"

#include <gtest/gtest.h>

namespace riskbook {
namespace {

constexpr ParentOrder povBuy{7, Side::Buy, 1000};

SimulationConfig povMarket() {
    SimulationConfig config;
    config.seed = 42;
    config.buyProbability = 0.35;
    config.referencePrice = 100;
    config.maxPriceOffset = 0;
    config.minQuantity = config.maxQuantity = 5;
    config.marketOrderProbability = config.cancellationProbability = 0;
    return config;
}

void comparePov(Side side) {
    MarketSimulator baseline{SimulationConfig{}};
    MarketSimulator checked{SimulationConfig{}};
    const ParentOrder parent{7, side, 1000};
    const PovExecutor executor{PovStrategy{1000}, 4, 16};
    const auto expected = executor.execute(baseline, parent, 2);
    PortfolioLedger ledger{20000000};
    const auto result = executor.executeWithRisk(
        checked, parent, 2, ledger.portfolio(), PreTradeRiskManager{{}});
    EXPECT_FALSE(result.rejection.has_value());
    ASSERT_TRUE(result.report.has_value());
    ASSERT_TRUE(result.terminal.has_value());
    const auto& actual = *result.report;
    EXPECT_EQ(actual.submissionPolicy, SubmissionPolicy::RetryUnfilled);
    EXPECT_EQ(actual.parent, expected.parent);
    EXPECT_EQ(actual.startTime, expected.startTime);
    EXPECT_EQ(actual.endTime, expected.endTime);
    EXPECT_EQ(actual.arrivalBid, expected.arrivalBid);
    EXPECT_EQ(actual.arrivalAsk, expected.arrivalAsk);
    EXPECT_EQ(actual.terminalBid, expected.terminalBid);
    EXPECT_EQ(actual.terminalAsk, expected.terminalAsk);
    EXPECT_EQ(actual.externalTradedVolume, expected.externalTradedVolume);
    ASSERT_EQ(actual.executions.size(), expected.executions.size());
    EXPECT_FALSE(actual.executions.empty());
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
    EXPECT_EQ(replay.position, result.terminal->position);
    EXPECT_EQ(replay.cashCents, result.terminal->cashCents);
    EXPECT_EQ(replay.equityCents, result.terminal->equityCents);
}

TEST(RiskPovTest, UnrestrictedBuyMatchesLegacy) {
    comparePov(Side::Buy);
}

TEST(RiskPovTest, UnrestrictedSellMatchesLegacy) {
    comparePov(Side::Sell);
}

TEST(RiskPovTest, NoExternalVolumeMeansNoAttempt) {
    auto config = povMarket();
    config.buyProbability = 0;
    MarketSimulator sim{config};
    RiskLimits limits;
    limits.maxChildQuantity = 0;
    const PovExecutor executor{PovStrategy{10000}, 2, 20};
    const auto result = executor.executeWithRisk(
        sim, povBuy, 0, Portfolio{0}, PreTradeRiskManager{limits});
    EXPECT_FALSE(result.rejection.has_value());
    ASSERT_TRUE(result.report.has_value());
    EXPECT_TRUE(result.report->executions.empty());
    EXPECT_EQ(result.report->externalTradedVolume, 0);
    EXPECT_EQ(sim.currentTime(), 2.0);
}

TEST(RiskPovTest, ShortBanStopsAtParentAdmission) {
    MarketSimulator sim{povMarket()};
    RiskLimits limits;
    limits.allowShortSelling = false;
    const PovExecutor executor{PovStrategy{1000}, 2, 20};
    const auto result = executor.executeWithRisk(
        sim, {7, Side::Sell, 10}, 1, Portfolio{0}, PreTradeRiskManager{limits});
    EXPECT_FALSE(result.report.has_value());
    EXPECT_FALSE(result.terminal.has_value());
    ASSERT_TRUE(result.rejection.has_value());
    EXPECT_FALSE(result.rejection->childAttempt().has_value());
    EXPECT_EQ(sim.currentTime(), 1.0);
}

TEST(RiskPovTest, FirstRejectionStillObservesFullExternalVolume) {
    MarketSimulator sim{povMarket()};
    MarketSimulator control{povMarket()};
    control.advanceTo(2);
    RiskLimits limits;
    limits.maxChildQuantity = 0;
    const PovExecutor executor{PovStrategy{10000}, 2, 20};
    const auto result = executor.executeWithRisk(
        sim, povBuy, 0, Portfolio{0}, PreTradeRiskManager{limits});
    ASSERT_TRUE(result.report.has_value());
    EXPECT_TRUE(result.report->executions.empty());
    ASSERT_TRUE(result.rejection.has_value());
    EXPECT_EQ(result.rejection->childAttempt(), 0U);
    EXPECT_EQ(result.report->externalTradedVolume, control.stats().tradedVolume);
    EXPECT_EQ(sim.stats(), control.stats());
    EXPECT_EQ(sim.currentTime(), 2.0);
}

TEST(RiskPovTest, PartialFillsRemainEligibleForLaterAttempts) {
    MarketSimulator sim{povMarket()};
    const PovExecutor executor{PovStrategy{10000}, 2, 20};
    PortfolioLedger ledger{100000};
    RiskLimits limits;
    limits.enforceCashBuyingPower = true;
    limits.maxParentNotionalCents = 100000;
    const auto result = executor.executeWithRisk(
        sim, povBuy, 0, ledger.portfolio(), PreTradeRiskManager{limits});
    ASSERT_TRUE(result.report.has_value());
    EXPECT_FALSE(result.rejection.has_value());
    Quantity filled = 0;
    Quantity residual = 0;
    bool retried = false;
    for (const auto& child : result.report->executions) {
        if (residual > 0) {
            EXPECT_TRUE(child.requestedQuantity() >= residual);
            retried = retried || child.executedQuantity() > 0;
        }
        filled += child.executedQuantity();
        residual = child.unfilledQuantity();
    }
    EXPECT_TRUE(retried);
    const auto replay = ledger.applyReport(*result.report);
    EXPECT_EQ(replay.position, filled);
    EXPECT_EQ(replay.cashCents, 100000 - 100 * filled);
    ASSERT_TRUE(result.terminal.has_value());
    EXPECT_EQ(result.terminal->cashCents, replay.cashCents);
}

void checkPovStop(bool cash) {
    const PovExecutor executor{PovStrategy{10000}, 2, 20};
    MarketSimulator reference{povMarket()};
    const auto full = executor.execute(reference, povBuy);
    Quantity firstFill = 0;
    for (const auto& execution : full.executions) {
        firstFill = execution.executedQuantity();
        if (firstFill > 0) {
            break;
        }
    }
    ASSERT_TRUE(firstFill > 0);
    RiskLimits limits;
    limits.enforceCashBuyingPower = cash;
    if (!cash) {
        limits.maxParentNotionalCents = 100 * firstFill;
    }
    PortfolioLedger ledger{100 * firstFill};
    MarketSimulator sim{povMarket()};
    const auto result = executor.executeWithRisk(
        sim, povBuy, 0, ledger.portfolio(), PreTradeRiskManager{limits});
    ASSERT_TRUE(result.report.has_value());
    ASSERT_TRUE(result.rejection.has_value());
    const auto detail = result.rejection->rejection();
    ASSERT_TRUE(detail.has_value());
    EXPECT_EQ(detail->reason, cash ? RiskRejectionReason::InsufficientCash
                                  : RiskRejectionReason::ParentNotionalExceeded);
    EXPECT_EQ(result.rejection->childAttempt(), result.report->executions.size());
    EXPECT_EQ(sim.currentTime(), 2.0);
    EXPECT_EQ(ledger.portfolio().position(), 0);
    const auto replay = ledger.applyReport(*result.report);
    EXPECT_EQ(replay.position, firstFill);
    EXPECT_EQ(replay.cashCents, 0);
    ASSERT_TRUE(result.terminal.has_value());
    EXPECT_EQ(result.terminal->position, replay.position);
}

TEST(RiskPovTest, CashRejectionRetainsEarlierFills) {
    checkPovStop(true);
}

TEST(RiskPovTest, ParentBudgetUsesCumulativeFills) {
    checkPovStop(false);
}

TEST(RiskPovTest, RequiredExposureMarkUnavailableAtArrival) {
    MarketSimulator sim{povMarket()};
    RiskLimits limits;
    limits.maxGrossExposureCents = 100000;
    const PovExecutor executor{PovStrategy{1000}, 2, 20};
    const auto result = executor.executeWithRisk(
        sim, povBuy, 0, Portfolio{0}, PreTradeRiskManager{limits});
    ASSERT_TRUE(result.rejection.has_value());
    const auto detail = result.rejection->rejection();
    ASSERT_TRUE(detail.has_value());
    EXPECT_EQ(detail->reason, RiskRejectionReason::MissingRiskPrice);
    EXPECT_FALSE(result.report.has_value());
}

} // namespace
} // namespace riskbook
