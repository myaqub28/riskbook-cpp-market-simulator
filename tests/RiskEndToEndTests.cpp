#include "riskbook/PortfolioLedger.hpp"
#include "riskbook/PovExecutor.hpp"
#include "riskbook/RiskExecutionSummary.hpp"
#include "riskbook/TwapExecutor.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <stdexcept>

namespace riskbook {
namespace {

constexpr std::int64_t openingCash = 20000000;

template<class Check>
void eachExecutor(Check check) {
    {
        SCOPED_TRACE("Immediate");
        check(TwapExecutor{TwapStrategy{4, 1}});
    }
    {
        SCOPED_TRACE("TWAP");
        check(TwapExecutor{TwapStrategy{4, 4}});
    }
    {
        SCOPED_TRACE("POV");
        check(PovExecutor{PovStrategy{1000}, 4, 16});
    }
}

// Reconstruct balances from individual trades, independently of report totals.
void reconcileRun(const ParentOrder& parent, const RiskExecutionResult& result,
                  PortfolioLedger& ledger, RiskOutcome expected) {
    const auto summary = summarizeRiskExecution(parent, result);
    EXPECT_EQ(summary.outcome, expected);
    ASSERT_TRUE(result.report.has_value());
    ASSERT_TRUE(summary.terminal.has_value());
    EXPECT_EQ(summary.submittedChildren, result.report->executions.size());
    const auto before = ledger.portfolio();
    Quantity filled = 0;
    std::int64_t cost = 0;
    for (const auto& execution : result.report->executions) {
        for (const auto& trade : execution.result.trades()) {
            EXPECT_EQ(trade.takerSide, parent.side);
            filled += trade.quantity;
            cost += trade.quantity * trade.price;
        }
    }
    const int sign = parent.side == Side::Buy ? 1 : -1;
    EXPECT_EQ(summary.executedQuantity, filled);
    EXPECT_EQ(summary.remainingQuantity, parent.quantity - filled);
    EXPECT_EQ(summary.fillRate, static_cast<double>(filled) / parent.quantity);
    EXPECT_EQ(summary.terminal->position, before.position() + sign * filled);
    EXPECT_EQ(summary.terminal->cashCents, before.cashCents() - sign * cost);
    const auto snapshot = ledger.applyReport(*result.report);
    EXPECT_EQ(snapshot.position, summary.terminal->position);
    EXPECT_EQ(snapshot.cashCents, summary.terminal->cashCents);
    EXPECT_EQ(snapshot.equityCents, summary.terminal->equityCents);
    EXPECT_EQ(snapshot.realizedPnlCents, summary.terminal->realizedPnlCents);
    EXPECT_EQ(snapshot.totalPnlCents, summary.terminal->totalPnlCents);
    EXPECT_THROW((void)ledger.applyReport(*result.report), std::invalid_argument);
    EXPECT_EQ(ledger.portfolio().position(), snapshot.position);
    EXPECT_EQ(ledger.portfolio().cashCents(), snapshot.cashCents);
}

TEST(RiskEndToEndTest, RoundTripAcrossAllExecutors) {
    eachExecutor([](const auto& executor) {
        MarketSimulator sim{SimulationConfig{}};
        PortfolioLedger ledger{openingCash};
        RiskLimits limits;
        limits.allowShortSelling = false;
        limits.enforceCashBuyingPower = true;
        limits.maxLongPosition = 100;
        for (const auto parent : {ParentOrder{1, Side::Buy, 100},
                                  ParentOrder{2, Side::Sell, 100}}) {
            const auto result = executor.executeWithRisk(
                sim, parent, 2, ledger.portfolio(), PreTradeRiskManager{limits});
            EXPECT_FALSE(result.rejection.has_value());
            reconcileRun(parent, result, ledger, RiskOutcome::Completed);
            EXPECT_EQ(ledger.portfolio().position(), parent.id == 1 ? 100 : 0);
        }
        EXPECT_NEAR(ledger.portfolio().realizedPnlCents(),
                    ledger.portfolio().cashCents() - openingCash, 1e-8L);
    });
}

TEST(RiskEndToEndTest, ShortSaleAcrossAllExecutors) {
    eachExecutor([](const auto& executor) {
        MarketSimulator sim{SimulationConfig{}};
        PortfolioLedger ledger{openingCash};
        const ParentOrder parent{3, Side::Sell, 100};
        const auto result = executor.executeWithRisk(
            sim, parent, 2, ledger.portfolio(), PreTradeRiskManager{{}});
        reconcileRun(parent, result, ledger, RiskOutcome::Completed);
        EXPECT_EQ(ledger.portfolio().position(), -100);
        EXPECT_TRUE(ledger.portfolio().cashCents() > openingCash);
    });
}

TEST(RiskEndToEndTest, ParentDenialAcrossAllExecutors) {
    eachExecutor([](const auto& executor) {
        MarketSimulator sim{SimulationConfig{}};
        PortfolioLedger ledger{openingCash};
        RiskLimits limits;
        limits.maxParentQuantity = 99;
        const ParentOrder parent{4, Side::Buy, 100};
        const auto result = executor.executeWithRisk(
            sim, parent, 2, ledger.portfolio(), PreTradeRiskManager{limits});
        const auto s = summarizeRiskExecution(parent, result);
        EXPECT_EQ(s.outcome, RiskOutcome::ParentRejected);
        EXPECT_FALSE(result.report.has_value());
        EXPECT_FALSE(s.terminal.has_value());
        EXPECT_EQ(s.remainingQuantity, 100);
        ASSERT_TRUE(s.rejection.has_value());
        EXPECT_EQ(s.rejection->rejection().value().reason,
                  RiskRejectionReason::ParentQuantityExceeded);
        EXPECT_EQ(ledger.portfolio().cashCents(), openingCash);
    });
}

TEST(RiskEndToEndTest, FirstChildDenialAcrossAllExecutors) {
    eachExecutor([](const auto& executor) {
        MarketSimulator sim{SimulationConfig{}};
        PortfolioLedger ledger{openingCash};
        RiskLimits limits;
        limits.maxChildQuantity = 0;
        const ParentOrder parent{5, Side::Buy, 100};
        const auto result = executor.executeWithRisk(
            sim, parent, 2, ledger.portfolio(), PreTradeRiskManager{limits});
        reconcileRun(parent, result, ledger, RiskOutcome::ChildRejected);
        ASSERT_TRUE(result.rejection.has_value());
        EXPECT_EQ(result.rejection->childAttempt(), 0U);
        EXPECT_EQ(result.rejection->rejection().value().reason,
                  RiskRejectionReason::ChildQuantityExceeded);
        EXPECT_EQ(ledger.portfolio().position(), 0);
    });
}

TEST(RiskEndToEndTest, TwapRetainsEarlierFillsOnCashDenial) {
    SimulationConfig config;
    config.referencePrice = 100;
    config.maxPriceOffset = 0;
    config.minQuantity = config.maxQuantity = 5;
    config.buyProbability = 0;
    config.marketOrderProbability = config.cancellationProbability = 0;
    MarketSimulator sim{config};
    PortfolioLedger ledger{1000};
    RiskLimits limits;
    limits.enforceCashBuyingPower = true;
    const ParentOrder parent{6, Side::Buy, 20};
    const auto result = TwapExecutor{TwapStrategy{4, 4}}.executeWithRisk(
        sim, parent, 1, ledger.portfolio(), PreTradeRiskManager{limits});
    reconcileRun(parent, result, ledger, RiskOutcome::ChildRejected);
    EXPECT_EQ(ledger.portfolio().position(), 10);
    EXPECT_EQ(ledger.portfolio().cashCents(), 0);
}

TEST(RiskEndToEndTest, NoExternalVolumeLeavesPovIncomplete) {
    SimulationConfig config;
    config.buyProbability = 1;
    config.marketOrderProbability = config.cancellationProbability = 0;
    MarketSimulator sim{config};
    PortfolioLedger ledger{openingCash};
    const ParentOrder parent{7, Side::Buy, 100};
    const auto result = PovExecutor{PovStrategy{1000}, 4, 16}.executeWithRisk(
        sim, parent, 2, ledger.portfolio(), PreTradeRiskManager{{}});
    reconcileRun(parent, result, ledger, RiskOutcome::Incomplete);
    EXPECT_FALSE(result.rejection.has_value());
    ASSERT_TRUE(result.report.has_value());
    EXPECT_TRUE(result.report->executions.empty());
    EXPECT_EQ(ledger.portfolio().position(), 0);
}

} // namespace
} // namespace riskbook
