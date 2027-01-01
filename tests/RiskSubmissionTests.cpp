#include "riskbook/MarketSimulator.hpp"

#include <gtest/gtest.h>

namespace riskbook {
namespace {

// Each event adds five shares at 100 cents to the same side.
SimulationConfig oneSidedMarket(Side maker) {
    SimulationConfig config;
    config.referencePrice = 100;
    config.maxPriceOffset = 0;
    config.minQuantity = config.maxQuantity = 5;
    config.buyProbability = maker == Side::Buy ? 1.0 : 0.0;
    config.cancellationProbability = config.marketOrderProbability = 0.0;
    return config;
}

struct SubmissionCase {
    MarketSimulator simulator{oneSidedMarket(Side::Sell)};
    Portfolio account{800};
    ParentOrder parent{10, Side::Buy, 20};
    ScheduledOrder child{10, 0, Side::Buy, 8, 0.0};
    RiskLimits limits{};
    ParentProgress progress{};

    RiskSubmission submit(std::optional<Price> mark = std::nullopt) {
        return simulator.submitRiskCheckedChild(
            child, parent, 7, progress, account, PreTradeRiskManager{limits}, mark);
    }
};

void verifyDenied(const RiskSubmission& result, RiskRejectionReason reason) {
    EXPECT_FALSE(result.execution.has_value());
    EXPECT_FALSE(result.decision.approved());
    EXPECT_EQ(result.decision.parentId(), 10U);
    EXPECT_EQ(result.decision.childAttempt(), 7U);
    const auto failure = result.decision.rejection();
    ASSERT_TRUE(failure.has_value());
    EXPECT_EQ(failure->reason, reason);
}

TEST(RiskSubmissionTest, InvalidChildReturnsDecisionBeforePreview) {
    SubmissionCase x;
    x.child.quantity = 0;
    verifyDenied(x.submit(), RiskRejectionReason::InvalidRequest);
    x.child.quantity = 8;
    x.child.side = static_cast<Side>(42);
    verifyDenied(x.submit(), RiskRejectionReason::InvalidRequest);
}

TEST(RiskSubmissionTest, RejectsMismatchedParent) {
    SubmissionCase x;
    x.child.parentId = 11;
    verifyDenied(x.submit(), RiskRejectionReason::InvalidRequest);
}

TEST(RiskSubmissionTest, RejectionPreservesBookClockStatisticsAndAccount) {
    SubmissionCase x;
    x.simulator.run(4);
    const auto& book = x.simulator.orderBook();
    const auto before = book.previewMarketOrder(Side::Buy, 20);
    const auto time = x.simulator.currentTime();
    const auto stats = x.simulator.stats();
    x.limits.maxChildNotionalCents = 799;
    verifyDenied(x.submit(), RiskRejectionReason::ChildNotionalExceeded);
    EXPECT_EQ(book.previewMarketOrder(Side::Buy, 20), before);
    EXPECT_EQ(book.askQuantityAt(100), 20);
    EXPECT_EQ(x.simulator.activeOrderCount(), 4U);
    EXPECT_EQ(x.simulator.currentTime(), time);
    EXPECT_EQ(x.simulator.eventCount(), 4U);
    EXPECT_EQ(x.simulator.stats(), stats);
    EXPECT_EQ(x.account.cashCents(), 800);
    EXPECT_EQ(x.account.position(), 0);
}

TEST(RiskSubmissionTest, RejectionsDoNotConsumeIdsOrDisturbReplay) {
    SubmissionCase x;
    MarketSimulator control{oneSidedMarket(Side::Sell)};
    x.simulator.run(4);
    control.run(4);
    x.limits.maxChildQuantity = 7;
    for (int i = 0; i < 3; ++i) {
        verifyDenied(x.submit(), RiskRejectionReason::ChildQuantityExceeded);
    }
    x.limits.maxChildQuantity = 8;
    const auto checked = x.submit();
    const auto baseline = control.submitStrategyOrder(x.child);
    ASSERT_TRUE(checked.execution.has_value());
    EXPECT_EQ(checked.execution->result.order().id, baseline.result.order().id);
    EXPECT_EQ(checked.execution->result.trades(), baseline.result.trades());
    EXPECT_EQ(x.simulator.step(), control.step());
    EXPECT_EQ(x.simulator.stats(), control.stats());
}

TEST(RiskSubmissionTest, ApprovalMatchesMultipleMakersWithoutBookingFillsTwice) {
    SubmissionCase x;
    x.simulator.run(2);
    x.limits.enforceCashBuyingPower = true;
    const auto result = x.submit();
    EXPECT_TRUE(result.decision.approved());
    ASSERT_TRUE(result.execution.has_value());
    const auto& trades = result.execution->result.trades();
    ASSERT_EQ(trades.size(), 2U);
    EXPECT_EQ(trades[0].quantity, 5);
    EXPECT_EQ(trades[1].quantity, 3);
    EXPECT_EQ(x.simulator.activeOrderCount(), 1U);
    EXPECT_EQ(x.simulator.orderBook().askQuantityAt(100), 2);
    EXPECT_EQ(x.account.position(), 0);
    EXPECT_EQ(x.account.cashCents(), 800);
}

TEST(RiskSubmissionTest, EmptyBookIsAnApprovedZeroFill) {
    SubmissionCase x;
    x.limits.enforceCashBuyingPower = true;
    const auto result = x.submit();
    EXPECT_TRUE(result.decision.approved());
    ASSERT_TRUE(result.execution.has_value());
    EXPECT_EQ(result.execution->executedQuantity(), 0);
    EXPECT_EQ(result.execution->unfilledQuantity(), 8);
}

TEST(RiskSubmissionTest, PartialLiquidityConsumesOnlyExecutableBudget) {
    SubmissionCase x;
    x.simulator.run(1);
    x.limits.maxChildNotionalCents = 500;
    const auto result = x.submit();
    ASSERT_TRUE(result.execution.has_value());
    EXPECT_EQ(result.execution->executedQuantity(), 5);
    EXPECT_EQ(result.execution->unfilledQuantity(), 3);
    EXPECT_EQ(x.simulator.activeOrderCount(), 0U);
}

TEST(RiskSubmissionTest, RejectsUnfundedSweepBeforeMatching) {
    SubmissionCase x;
    x.simulator.run(2);
    x.account = Portfolio{799};
    x.limits.enforceCashBuyingPower = true;
    verifyDenied(x.submit(), RiskRejectionReason::InsufficientCash);
    EXPECT_EQ(x.simulator.orderBook().askQuantityAt(100), 10);
}

TEST(RiskSubmissionTest, RechecksMarkAtSubmission) {
    SubmissionCase x;
    x.simulator.run(2);
    x.limits.maxGrossExposureCents = 800;
    verifyDenied(x.submit(), RiskRejectionReason::MissingRiskPrice);
    verifyDenied(x.submit(101), RiskRejectionReason::GrossExposureExceeded);
    EXPECT_TRUE(x.submit(100).execution.has_value());
}

TEST(RiskSubmissionTest, PriorFillsCountAgainstParentBudget) {
    SubmissionCase x;
    x.simulator.run(2);
    x.account.applyFill(Side::Buy, 100, 2);
    x.progress = {2, 200};
    x.limits.maxParentNotionalCents = 999;
    verifyDenied(x.submit(), RiskRejectionReason::ParentNotionalExceeded);
    EXPECT_EQ(x.account.position(), 2);
    EXPECT_EQ(x.account.cashCents(), 600);
}

TEST(RiskSubmissionTest, SellRespectsShortPermissionAndMatchesBids) {
    MarketSimulator simulator{oneSidedMarket(Side::Buy)};
    simulator.run(2);
    const ParentOrder parent{10, Side::Sell, 8};
    const ScheduledOrder child{10, 0, Side::Sell, 8, 0.0};
    Portfolio account{800};
    RiskLimits limits;
    limits.allowShortSelling = false;
    const PreTradeRiskManager manager{limits};
    verifyDenied(simulator.submitRiskCheckedChild(child, parent, 7, {}, account, manager),
                 RiskRejectionReason::ShortSellingDisabled);
    account.applyFill(Side::Buy, 100, 8);
    const auto result = simulator.submitRiskCheckedChild(child, parent, 8, {}, account, manager);
    ASSERT_TRUE(result.execution.has_value());
    EXPECT_EQ(result.execution->executedQuantity(), 8);
    EXPECT_EQ(simulator.orderBook().bidQuantityAt(100), 2);
}

} // namespace
} // namespace riskbook
