#include "riskbook/RiskExecutionSession.hpp"
#include "riskbook/PortfolioLedger.hpp"

#include <gtest/gtest.h>

#include <stdexcept>
#include <type_traits>

namespace riskbook {
namespace {

using Session = RiskExecutionSession;
constexpr auto fixed = SubmissionPolicy::FixedSchedule;
constexpr auto retry = SubmissionPolicy::RetryUnfilled;
constexpr ParentOrder buyTen{1, Side::Buy, 10};

static_assert(!std::is_copy_constructible_v<Session>);
static_assert(!std::is_move_constructible_v<Session>);

SimulationConfig sessionMarket(bool bids = false) {
    SimulationConfig config;
    config.referencePrice = 100;
    config.maxPriceOffset = 0;
    config.minQuantity = config.maxQuantity = 5;
    config.buyProbability = bids ? 1.0 : 0.0;
    config.marketOrderProbability = config.cancellationProbability = 0;
    return config;
}

ScheduledOrder slice(Quantity size, std::size_t index = 0) {
    return {1, index, Side::Buy, size, 0};
}

TEST(RiskExecutionSessionTest, FailedAdmissionCannotSubmitOrPublish) {
    MarketSimulator sim{sessionMarket()};
    sim.run(2);
    RiskLimits limits;
    limits.maxLongPosition = 9;
    Session session{sim, buyTen, fixed, Portfolio{1000}, PreTradeRiskManager{limits}};
    EXPECT_FALSE(session.admission().approved());
    EXPECT_FALSE(session.canSubmit());
    EXPECT_THROW((void)session.submit(slice(5)), std::logic_error);
    EXPECT_THROW((void)session.takeExecutions(), std::logic_error);
    EXPECT_EQ(sim.orderBook().askQuantityAt(100), 10);
}

TEST(RiskExecutionSessionTest, InvalidPolicyRejected) {
    MarketSimulator sim{sessionMarket()};
    EXPECT_THROW((void)Session(sim, buyTen, static_cast<SubmissionPolicy>(9),
                              Portfolio{0}, PreTradeRiskManager{{}}), std::invalid_argument);
}

TEST(RiskExecutionSessionTest, MultipleMakersUpdateOnlyWorkingCopy) {
    MarketSimulator sim{sessionMarket()};
    sim.run(2);
    const Portfolio opening{1000};
    Session session{sim, buyTen, fixed, opening, PreTradeRiskManager{{}}};
    ASSERT_TRUE(session.submit(slice(8)).approved());
    EXPECT_EQ(session.progress().executedQuantity, 8);
    EXPECT_EQ(session.progress().executedNotionalCents, 800);
    EXPECT_EQ(session.portfolio().cashCents(), 200);
    EXPECT_EQ(session.portfolio().position(), 8);
    EXPECT_EQ(opening.position(), 0);
    EXPECT_EQ(opening.cashCents(), 1000);
}

TEST(RiskExecutionSessionTest, SecondChildUsesRemainingCash) {
    MarketSimulator sim{sessionMarket()};
    sim.run(2);
    RiskLimits limits;
    limits.enforceCashBuyingPower = true;
    Session session{sim, buyTen, fixed, Portfolio{999}, PreTradeRiskManager{limits}};
    ASSERT_TRUE(session.submit(slice(5)).approved());
    const auto denied = session.submit(slice(5, 1));
    ASSERT_TRUE(denied.rejection().has_value());
    EXPECT_EQ(denied.rejection()->reason, RiskRejectionReason::InsufficientCash);
    EXPECT_EQ(denied.childAttempt(), 1U);
    EXPECT_FALSE(session.canSubmit());
    EXPECT_THROW((void)session.submit(slice(1)), std::logic_error);
    EXPECT_EQ(session.portfolio().cashCents(), 499);
    EXPECT_EQ(sim.orderBook().askQuantityAt(100), 5);
    const auto entries = session.takeExecutions();
    ASSERT_EQ(entries.size(), 1U);
    EXPECT_EQ(entries.front().executedQuantity(), 5);
}

TEST(RiskExecutionSessionTest, RetryUsesOnlyActuallyExecutedSharesAndValue) {
    MarketSimulator sim{sessionMarket()};
    sim.run(1);
    RiskLimits limits;
    limits.maxParentNotionalCents = 1000;
    Session session{sim, buyTen, retry, Portfolio{1000}, PreTradeRiskManager{limits}};
    ASSERT_TRUE(session.submit(slice(10)).approved());
    EXPECT_TRUE(session.canSubmit());
    EXPECT_EQ(session.progress().executedQuantity, 5);
    sim.run(1);
    ASSERT_TRUE(session.submit(slice(5, 1)).approved());
    EXPECT_FALSE(session.canSubmit());
    EXPECT_EQ(session.progress().executedNotionalCents, 1000);
    EXPECT_EQ(session.portfolio().position(), 10);
    EXPECT_EQ(session.portfolio().cashCents(), 0);
    EXPECT_EQ(session.takeExecutions().size(), 2U);
}

TEST(RiskExecutionSessionTest, FixedScheduleCannotReuseUnfilledShares) {
    MarketSimulator sim{sessionMarket()};
    sim.run(1);
    Session session{sim, buyTen, fixed, Portfolio{1000}, PreTradeRiskManager{{}}};
    ASSERT_TRUE(session.submit(slice(8)).approved());
    sim.run(1);
    const auto denied = session.submit(slice(3, 1));
    ASSERT_TRUE(denied.rejection().has_value());
    EXPECT_EQ(denied.rejection()->reason, RiskRejectionReason::InvalidRequest);
    EXPECT_EQ(session.progress().executedQuantity, 5);
    EXPECT_EQ(sim.orderBook().askQuantityAt(100), 5);
}

TEST(RiskExecutionSessionTest, EmptySweepIsRecordedAndCanBeRetried) {
    MarketSimulator sim{sessionMarket()};
    Session session{sim, buyTen, retry, Portfolio{1000}, PreTradeRiskManager{{}}};
    ASSERT_TRUE(session.submit(slice(10)).approved());
    EXPECT_EQ(session.progress().executedNotionalCents, 0);
    sim.run(2);
    const auto decision = session.submit(slice(10, 2));
    EXPECT_TRUE(decision.approved());
    EXPECT_EQ(decision.childAttempt(), 1U);
    const auto entries = session.takeExecutions();
    ASSERT_EQ(entries.size(), 2U);
    EXPECT_EQ(entries.front().executedQuantity(), 0);
    EXPECT_EQ(entries.back().executedQuantity(), 10);
}

TEST(RiskExecutionSessionTest, RevaluationCanStopAnAdmittedParent) {
    MarketSimulator sim{sessionMarket()};
    sim.run(2);
    RiskLimits limits;
    limits.maxGrossExposureCents = 1000;
    Session session{sim, buyTen, fixed, Portfolio{1000}, PreTradeRiskManager{limits}, 100};
    ASSERT_TRUE(session.submit(slice(5), 100).approved());
    EXPECT_FALSE(session.submit(slice(5, 1), 101).approved());
    ASSERT_TRUE(session.rejection().has_value());
    EXPECT_EQ(session.portfolio().position(), 5);
    EXPECT_EQ(session.progress().executedNotionalCents, 500);
}

TEST(RiskExecutionSessionTest, SellReversalRealizesOnlyClosedShares) {
    MarketSimulator sim{sessionMarket(true)};
    sim.run(2);
    Portfolio opening{1000};
    opening.applyFill(Side::Buy, 90, 4);
    Session session{sim, {1, Side::Sell, 10}, fixed, opening, PreTradeRiskManager{{}}};
    ASSERT_TRUE(session.submit({1, 0, Side::Sell, 10, 0}).approved());
    EXPECT_EQ(session.portfolio().position(), -6);
    EXPECT_EQ(session.portfolio().realizedPnlCents(), 40);
    EXPECT_EQ(session.portfolio().averageEntryCents(), 100);
    EXPECT_EQ(session.progress().executedNotionalCents, 1000);
    EXPECT_EQ(session.portfolio().cashCents(), 1640);
}

TEST(RiskExecutionSessionTest, LedgerReplayMatchesWorkingCopyExactlyOnce) {
    MarketSimulator sim{sessionMarket()};
    PortfolioLedger ledger{1000};
    Session session{sim, buyTen, retry, ledger.portfolio(), PreTradeRiskManager{{}}};
    sim.run(1);
    ASSERT_TRUE(session.submit(slice(10)).approved());
    sim.run(1);
    ASSERT_TRUE(session.submit(slice(5, 1)).approved());
    ExecutionReport report{};
    report.parent = buyTen;
    report.submissionPolicy = retry;
    report.endTime = sim.currentTime();
    report.executions = session.takeExecutions();
    EXPECT_THROW((void)session.takeExecutions(), std::logic_error);
    EXPECT_EQ(ledger.portfolio().position(), 0);
    (void)ledger.applyReport(report);
    EXPECT_EQ(ledger.portfolio().cashCents(), session.portfolio().cashCents());
    EXPECT_EQ(ledger.portfolio().position(), session.portfolio().position());
    EXPECT_EQ(ledger.portfolio().averageEntryCents(), session.portfolio().averageEntryCents());
    EXPECT_EQ(ledger.portfolio().realizedPnlCents(), session.portfolio().realizedPnlCents());
    EXPECT_THROW((void)ledger.applyReport(report), std::invalid_argument);
    EXPECT_EQ(ledger.portfolio().position(), 10);
}

} // namespace
} // namespace riskbook
