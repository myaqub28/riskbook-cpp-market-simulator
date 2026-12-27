#include "riskbook/PortfolioLedger.hpp"
#include "riskbook/StrategyExperiment.hpp"

#include <gtest/gtest.h>

#include <limits>
#include <stdexcept>
#include <utility>

namespace riskbook {
namespace {

ExecutionReport makeReport(Side side = Side::Buy, OrderId id = 1, double start = 0) {
    ExecutionReport r{};
    r.parent = {id, side, 10};
    r.startTime = start;
    r.endTime = start + 10;
    r.terminalBid = 100;
    r.terminalAsk = 101;
    return r;
}

void addChild(ExecutionReport& r, OrderId id, Quantity requested,
              Quantity filled, Price price = 100) {
    const auto i = r.executions.size();
    const auto side = r.parent.side;
    ExecutionResult result(Order{id, side, requested, std::nullopt});
    if (filled > 0) {
        result.recordTrade({999, id, price, filled, side});
    }
    r.executions.push_back({
        {r.parent.id, i, side, requested, static_cast<double>(i)},
        r.startTime + i, std::move(result)
    });
}

TEST(PortfolioLedgerTest, EmptyReportLeavesBalancesAlone) {
    PortfolioLedger ledger(1000);
    const auto s = ledger.applyReport(makeReport());
    EXPECT_EQ(s.position, 0);
    EXPECT_EQ(s.cashCents, 1000);
    EXPECT_EQ(s.totalPnlCents.value(), 0);
}

TEST(PortfolioLedgerTest, IgnoresCanceledQuantityAndBackgroundVolume) {
    auto r = makeReport();
    r.externalTradedVolume = 20000;
    addChild(r, 10, 10, 0);
    PortfolioLedger ledger(1000);
    EXPECT_EQ(ledger.applyReport(r).cashCents, 1000);
    EXPECT_EQ(ledger.portfolio().position(), 0);
}

TEST(PortfolioLedgerTest, AppliesEveryPriceLevelOfOneChild) {
    auto r = makeReport();
    addChild(r, 10, 10, 2);
    r.executions.front().result.recordTrade({998, 10, 102, 3, Side::Buy});
    PortfolioLedger ledger(1000);
    const auto s = ledger.applyReport(r);
    EXPECT_EQ(s.position, 5);
    EXPECT_EQ(s.cashCents, 494);
    EXPECT_EQ(s.totalPnlCents.value(), -3.5L);
}

TEST(PortfolioLedgerTest, CountsOnlyActualRetryFills) {
    auto r = makeReport();
    r.submissionPolicy = SubmissionPolicy::RetryUnfilled;
    addChild(r, 10, 10, 3);
    addChild(r, 11, 7, 4, 101);
    PortfolioLedger ledger(1000);
    const auto s = ledger.applyReport(r);
    EXPECT_EQ(s.position, 7);
    EXPECT_EQ(s.cashCents, 296);
}

TEST(PortfolioLedgerTest, FixedScheduleCannotResubmitCanceledShares) {
    auto r = makeReport();
    addChild(r, 10, 10, 3);
    addChild(r, 11, 7, 4);
    PortfolioLedger ledger(1000);
    EXPECT_THROW((void)ledger.applyReport(r), std::invalid_argument);
    EXPECT_EQ(ledger.portfolio().position(), 0);
}

TEST(PortfolioLedgerTest, DoesNotChargeResidualOpportunityCostToCash) {
    auto r = makeReport();
    r.arrivalBid = 89;
    r.arrivalAsk = 91;
    addChild(r, 10, 10, 3);
    PortfolioLedger ledger(1000);
    const auto s = ledger.applyReport(r);
    EXPECT_EQ(s.cashCents, 700);
    EXPECT_EQ(s.totalPnlCents.value(), 1.5L);
}

TEST(PortfolioLedgerTest, MissingMarkStillBooksShortSale) {
    auto r = makeReport(Side::Sell);
    r.terminalAsk.reset();
    addChild(r, 10, 10, 4);
    PortfolioLedger ledger(0);
    const auto s = ledger.applyReport(r);
    EXPECT_EQ(s.position, -4);
    EXPECT_EQ(s.cashCents, 400);
    EXPECT_FALSE(s.equityCents.has_value());
}

TEST(PortfolioLedgerTest, RejectsRepeatedParentEvenInLaterWindow) {
    auto r = makeReport();
    addChild(r, 10, 10, 4);
    PortfolioLedger ledger(1000);
    (void)ledger.applyReport(r);
    EXPECT_THROW((void)ledger.applyReport(makeReport(Side::Buy, 1, 10)),
                 std::invalid_argument);
    EXPECT_EQ(ledger.portfolio().cashCents(), 600);
}

TEST(PortfolioLedgerTest, RollsBackDuplicateChildAndAllowsCorrection) {
    auto r = makeReport();
    addChild(r, 10, 5, 5);
    addChild(r, 10, 5, 5);
    PortfolioLedger ledger(1000);
    EXPECT_THROW((void)ledger.applyReport(r), std::invalid_argument);
    EXPECT_EQ(ledger.portfolio().cashCents(), 1000);
    r.executions.pop_back();
    addChild(r, 11, 5, 5);
    EXPECT_EQ(ledger.applyReport(r).position, 10);
}

TEST(PortfolioLedgerTest, BadLaterParentReferenceRejectsWholeReport) {
    auto r = makeReport();
    addChild(r, 10, 5, 5);
    addChild(r, 11, 5, 5);
    r.executions.back().scheduledOrder.parentId = 2;
    PortfolioLedger ledger(1000);
    EXPECT_THROW((void)ledger.applyReport(r), std::invalid_argument);
    EXPECT_EQ(ledger.portfolio().position(), 0);
}

TEST(PortfolioLedgerTest, CashOverflowPreservesExistingAccountAndReplayState) {
    PortfolioLedger ledger(1000);
    auto first = makeReport();
    addChild(first, 10, 10, 2);
    (void)ledger.applyReport(first);
    auto r = makeReport(Side::Sell, 2, 10);
    addChild(r, 11, 1, 1, 110);
    addChild(r, 12, 1, 1, std::numeric_limits<Price>::max());
    EXPECT_THROW((void)ledger.applyReport(r), std::overflow_error);
    EXPECT_EQ(ledger.portfolio().cashCents(), 800);
    EXPECT_EQ(ledger.portfolio().realizedPnlCents(), 0);
    EXPECT_EQ(ledger.portfolio().position(), 2);
    r.executions.pop_back();
    EXPECT_EQ(ledger.applyReport(r).realizedPnlCents, 10);
}

TEST(PortfolioLedgerTest, RejectsOverlappingReports) {
    PortfolioLedger ledger(1000);
    (void)ledger.applyReport(makeReport());
    EXPECT_THROW((void)ledger.applyReport(makeReport(Side::Sell, 2, 9)),
                 std::invalid_argument);
}

TEST(PortfolioLedgerTest, EnforcesChildChronologyAndFiniteTimes) {
    auto r = makeReport();
    addChild(r, 10, 5, 5);
    addChild(r, 11, 5, 5);
    PortfolioLedger ledger(1000);
    r.executions.front().submissionTime = 2;
    EXPECT_THROW((void)ledger.applyReport(r), std::invalid_argument);
    r.executions.front().submissionTime = std::numeric_limits<double>::quiet_NaN();
    EXPECT_THROW((void)ledger.applyReport(r), std::invalid_argument);
}

TEST(PortfolioLedgerTest, RejectsUnknownPolicy) {
    auto r = makeReport();
    r.submissionPolicy = static_cast<SubmissionPolicy>(99);
    PortfolioLedger ledger(1000);
    EXPECT_THROW((void)ledger.applyReport(r), std::invalid_argument);
}

TEST(PortfolioLedgerTest, SequentialReportsReversePosition) {
    auto first = makeReport();
    addChild(first, 10, 10, 4);
    auto second = makeReport(Side::Sell, 2, 10);
    addChild(second, 11, 10, 6, 110);
    PortfolioLedger ledger(1000);
    (void)ledger.applyReport(first);
    const auto s = ledger.applyReport(second);
    EXPECT_EQ(s.position, -2);
    EXPECT_EQ(s.cashCents, 1260);
    EXPECT_EQ(s.realizedPnlCents, 40);
    EXPECT_EQ(s.totalPnlCents.value(), 59);
}

void reconcile(const ExecutionReport& r, const ExecutionMetrics& metrics) {
    PortfolioLedger ledger(100000000);
    const auto s = ledger.applyReport(r);
    Quantity shares = 0;
    std::int64_t notional = 0;
    for (const auto& child : r.executions) {
        for (const auto& t : child.result.trades()) {
            shares += t.quantity;
            notional += t.price * t.quantity;
        }
    }
    const int sign = r.parent.side == Side::Buy ? 1 : -1;
    EXPECT_EQ(shares, metrics.executedQuantity);
    EXPECT_EQ(s.position, sign * shares);
    EXPECT_EQ(s.cashCents, 100000000 - sign * notional);
    EXPECT_EQ(s.realizedPnlCents, 0);
    if (metrics.terminalMidpoint) {
        EXPECT_NEAR(s.markCents.value(), *metrics.terminalMidpoint * 100, 1e-8L);
        EXPECT_NEAR(s.totalPnlCents.value(),
                    sign * (shares * *metrics.terminalMidpoint * 100 - notional), 1e-6L);
    }
}

void checkStrategies(Side side) {
    StrategyExperimentConfig config{};
    config.execution.side = side;
    const StrategyExperiment experiment(config);
    const auto reports = experiment.runReports(42);
    const auto metrics = experiment.run(42);
    EXPECT_EQ(reports.immediate.executions.size(), 1U);
    EXPECT_EQ(reports.twap.executions.size(), config.execution.twapSlices);
    EXPECT_EQ(reports.pov.submissionPolicy, SubmissionPolicy::RetryUnfilled);
    reconcile(reports.immediate, metrics.immediate);
    reconcile(reports.twap, metrics.twap);
    reconcile(reports.pov, metrics.pov);
}

TEST(PortfolioLedgerTest, ReconcilesThreeSimulatedBuyStrategies) {
    checkStrategies(Side::Buy);
}

TEST(PortfolioLedgerTest, ReconcilesThreeSimulatedSellStrategies) {
    checkStrategies(Side::Sell);
}

} // namespace
} // namespace riskbook
