#include "riskbook/PreTradeRiskManager.hpp"

#include <gtest/gtest.h>

#include <initializer_list>
#include <limits>
#include <stdexcept>

namespace riskbook {
namespace {

using Reason = RiskRejectionReason;
constexpr auto maximum = std::numeric_limits<std::int64_t>::max();

struct Scenario {
    RiskLimits limits{};
    ParentOrder parent{17, Side::Buy, 100};
    ScheduledOrder child{17, 0, Side::Buy, 10, 1.0};
    ParentProgress progress{};
    Portfolio account{0};
    std::optional<Price> mark{};

    RiskDecision submit(std::initializer_list<PreviewFill> fills) const {
        return PreTradeRiskManager{limits}.evaluateChild(
            parent, child, 3, progress, account,
            std::span<const PreviewFill>{fills.begin(), fills.size()}, mark);
    }
};

void expectReason(RiskDecision result, Reason reason) {
    EXPECT_FALSE(result.approved());
    const auto rejection = result.rejection();
    ASSERT_TRUE(rejection.has_value());
    EXPECT_EQ(rejection->reason, reason);
}

TEST(PreTradeRiskManagerTest, RejectsNegativeConfiguration) {
    RiskLimits limits;
    limits.maxParentQuantity = -1;
    EXPECT_THROW((void)PreTradeRiskManager{limits}, std::invalid_argument);
}

TEST(PreTradeRiskManagerTest, CashControlRequiresPreview) {
    Scenario s;
    s.limits.enforceCashBuyingPower = true;
    const PreTradeRiskManager manager{s.limits};
    expectReason(manager.evaluateChild(s.parent, s.child, 0, {}, s.account),
                 Reason::PreviewUnavailable);
}

TEST(PreTradeRiskManagerTest, InvalidParentPrecedesCap) {
    Scenario s;
    s.limits.maxParentQuantity = 0;
    s.parent.id = 0;
    expectReason(PreTradeRiskManager{s.limits}.evaluateParent(s.parent, s.account),
                 Reason::InvalidRequest);
}

TEST(PreTradeRiskManagerTest, ParentAcceptsEqualityAndRejectsExcess) {
    Scenario s;
    s.limits.maxParentQuantity = 100;
    const PreTradeRiskManager manager{s.limits};
    EXPECT_TRUE(manager.evaluateParent(s.parent, s.account).approved());
    ++s.parent.quantity;
    expectReason(manager.evaluateParent(s.parent, s.account), Reason::ParentQuantityExceeded);
}

TEST(PreTradeRiskManagerTest, SlicingCannotBypassParentCap) {
    Scenario s;
    s.limits.maxParentQuantity = 99;
    s.limits.maxChildQuantity = 5;
    const auto result = s.submit({});
    expectReason(result, Reason::ParentQuantityExceeded);
    EXPECT_EQ(result.parentId(), 17U);
    EXPECT_EQ(result.childAttempt(), 3U);
}

TEST(PreTradeRiskManagerTest, ChildCapUsesRequestedQuantity) {
    Scenario s;
    s.limits.maxChildQuantity = 10;
    EXPECT_TRUE(s.submit({{100, 1}}).approved());
    s.limits.maxChildQuantity = 9;
    expectReason(s.submit({{100, 1}}), Reason::ChildQuantityExceeded);
}

TEST(PreTradeRiskManagerTest, RejectsMismatchedIdentityAndSide) {
    Scenario s;
    s.child.parentId = 18;
    expectReason(s.submit({}), Reason::InvalidRequest);
    s.child.parentId = 17;
    s.child.side = Side::Sell;
    expectReason(s.submit({}), Reason::InvalidRequest);
}

TEST(PreTradeRiskManagerTest, RejectsNonFiniteTime) {
    Scenario s;
    s.child.scheduledTime = std::numeric_limits<double>::infinity();
    expectReason(s.submit({}), Reason::InvalidRequest);
}

TEST(PreTradeRiskManagerTest, RetryUsesExecutedSharesOnly) {
    Scenario s;
    s.progress = {90, 900};
    EXPECT_TRUE(s.submit({{10, 10}}).approved());
    ++s.child.quantity;
    expectReason(s.submit({}), Reason::InvalidRequest);
}

TEST(PreTradeRiskManagerTest, RejectsImpossibleProgressBeforeSubtraction) {
    Scenario s;
    s.progress = {std::numeric_limits<Quantity>::min(), 0};
    expectReason(s.submit({}), Reason::InvalidRequest);
    s.progress = {101, 101};
    expectReason(s.submit({}), Reason::InvalidRequest);
    s.progress = {0, 1};
    expectReason(s.submit({}), Reason::InvalidRequest);
    s.progress = {5, 4};
    expectReason(s.submit({}), Reason::InvalidRequest);
}

TEST(PreTradeRiskManagerTest, QuantityOnlyChecksNeedNoDepth) {
    Scenario s;
    s.limits.maxChildQuantity = 10;
    const PreTradeRiskManager manager{s.limits};
    EXPECT_TRUE(manager.evaluateChild(s.parent, s.child, 0, {}, s.account).approved());
}

TEST(PreTradeRiskManagerTest, UnknownDepthDiffersFromEmptyBook) {
    Scenario s;
    s.limits.maxChildNotionalCents = 0;
    const PreTradeRiskManager manager{s.limits};
    expectReason(manager.evaluateChild(s.parent, s.child, 0, {}, s.account),
                 Reason::PreviewUnavailable);
    EXPECT_TRUE(s.submit({}).approved());
    expectReason(s.submit({{1, 1}}), Reason::ChildNotionalExceeded);
}

TEST(PreTradeRiskManagerTest, SweepsAllLevelsAndPreservesDiagnostics) {
    Scenario s;
    s.limits.maxChildNotionalCents = 1000;
    const auto result = s.submit({{100, 6}, {101, 4}});
    expectReason(result, Reason::ChildNotionalExceeded);
    const auto rejection = result.rejection();
    ASSERT_TRUE(rejection.has_value());
    EXPECT_EQ(rejection->measured, 1004);
    EXPECT_EQ(rejection->allowed, 1000);
}

TEST(PreTradeRiskManagerTest, PartialSweepUsesExecutableSharesOnly) {
    Scenario s;
    s.limits.maxChildNotionalCents = 200;
    EXPECT_TRUE(s.submit({{100, 2}}).approved());
}

TEST(PreTradeRiskManagerTest, CumulativeSellBudgetUsesPositiveProceeds) {
    Scenario s;
    s.parent.side = s.child.side = Side::Sell;
    s.progress = {5, 501};
    s.limits.maxParentNotionalCents = 1501;
    EXPECT_TRUE(s.submit({{100, 10}}).approved());
    s.limits.maxParentNotionalCents = 1500;
    s.limits.maxChildNotionalCents = 999;
    expectReason(s.submit({{100, 10}}), Reason::ParentNotionalExceeded);
    EXPECT_EQ(s.progress.executedNotionalCents, 501);
}

TEST(PreTradeRiskManagerTest, RejectsMalformedDepth) {
    Scenario s;
    expectReason(s.submit({{1, 0}}), Reason::InvalidRequest);
    expectReason(s.submit({{1, -1}}), Reason::InvalidRequest);
    expectReason(s.submit({{1, 6}, {1, 5}}), Reason::InvalidRequest);
    expectReason(s.submit({{0, 1}}), Reason::InvalidRiskPrice);
    expectReason(s.submit({{-1, 1}}), Reason::InvalidRiskPrice);
}

TEST(PreTradeRiskManagerTest, AcceptsExactIntegerMaximum) {
    Scenario s;
    s.limits.maxParentNotionalCents = maximum;
    EXPECT_TRUE(s.submit({{maximum, 1}}).approved());
    s.progress = {1, maximum - 1};
    EXPECT_TRUE(s.submit({{1, 1}}).approved());
}

TEST(PreTradeRiskManagerTest, RejectsProductOverflow) {
    Scenario s;
    expectReason(s.submit({{maximum / 2 + 1, 2}}), Reason::ArithmeticOverflow);
}

TEST(PreTradeRiskManagerTest, RejectsSweepAdditionOverflow) {
    Scenario s;
    expectReason(s.submit({{1, 1}, {maximum, 1}}), Reason::ArithmeticOverflow);
}

TEST(PreTradeRiskManagerTest, RejectsParentAdditionOverflow) {
    Scenario s;
    s.progress = {1, maximum};
    expectReason(s.submit({{1, 1}}), Reason::ArithmeticOverflow);
}

RiskDecision admit(const Scenario& s, Side side, Quantity quantity) {
    return PreTradeRiskManager{s.limits}.evaluateParent(
        ParentOrder{17, side, quantity}, s.account);
}

TEST(PreTradeRiskManagerTest, LongLimitIncludesOpeningInventory) {
    Scenario s;
    s.limits.maxLongPosition = 100;
    s.account.applyFill(Side::Buy, 1, 90);
    EXPECT_TRUE(admit(s, Side::Buy, 10).approved());
    const auto result = admit(s, Side::Buy, 11);
    expectReason(result, Reason::LongPositionExceeded);
    const auto rejection = result.rejection();
    ASSERT_TRUE(rejection.has_value());
    EXPECT_EQ(rejection->measured, 101);
    EXPECT_EQ(rejection->allowed, 100);
}

TEST(PreTradeRiskManagerTest, ShortLimitReportsPositiveMagnitude) {
    Scenario s;
    s.limits.maxShortPosition = 20;
    s.account.applyFill(Side::Sell, 1, 10);
    EXPECT_TRUE(admit(s, Side::Sell, 10).approved());
    const auto result = admit(s, Side::Sell, 11);
    expectReason(result, Reason::ShortPositionExceeded);
    const auto rejection = result.rejection();
    ASSERT_TRUE(rejection.has_value());
    EXPECT_EQ(rejection->measured, 21);
    EXPECT_EQ(rejection->allowed, 20);
}

TEST(PreTradeRiskManagerTest, ZeroCapsPreventOpeningEitherSide) {
    Scenario s;
    s.limits.maxLongPosition = 0;
    s.limits.maxShortPosition = 0;
    expectReason(admit(s, Side::Buy, 1), Reason::LongPositionExceeded);
    expectReason(admit(s, Side::Sell, 1), Reason::ShortPositionExceeded);
}

TEST(PreTradeRiskManagerTest, ShortBanAllowsClosingLongOnlyToFlat) {
    Scenario s;
    s.limits.allowShortSelling = false;
    s.limits.maxShortPosition = 100;
    s.account.applyFill(Side::Buy, 1, 5);
    EXPECT_TRUE(admit(s, Side::Sell, 5).approved());
    expectReason(admit(s, Side::Sell, 6), Reason::ShortSellingDisabled);
}

TEST(PreTradeRiskManagerTest, ShortBanAllowsCoveringExistingShort) {
    Scenario s;
    s.account.applyFill(Side::Sell, 1, 30);
    s.limits.allowShortSelling = false;
    EXPECT_TRUE(admit(s, Side::Buy, 5).approved());
    EXPECT_TRUE(admit(s, Side::Buy, 30).approved());
    expectReason(admit(s, Side::Sell, 1), Reason::ShortSellingDisabled);
}

TEST(PreTradeRiskManagerTest, ReducesLongBreachAndChecksNewShort) {
    Scenario s;
    s.account.applyFill(Side::Buy, 1, 1200);
    s.limits.maxLongPosition = 1000;
    s.limits.maxShortPosition = 50;
    EXPECT_TRUE(admit(s, Side::Sell, 100).approved());
    EXPECT_TRUE(admit(s, Side::Sell, 1250).approved());
    expectReason(admit(s, Side::Sell, 1251), Reason::ShortPositionExceeded);
    expectReason(admit(s, Side::Buy, 1), Reason::LongPositionExceeded);
}

TEST(PreTradeRiskManagerTest, ReducesShortBreachAndChecksNewLong) {
    Scenario s;
    s.account.applyFill(Side::Sell, 1, 1200);
    s.limits.maxShortPosition = 1000;
    s.limits.maxLongPosition = 50;
    EXPECT_TRUE(admit(s, Side::Buy, 100).approved());
    EXPECT_TRUE(admit(s, Side::Buy, 1250).approved());
    expectReason(admit(s, Side::Buy, 1251), Reason::LongPositionExceeded);
    expectReason(admit(s, Side::Sell, 1), Reason::ShortPositionExceeded);
}

TEST(PreTradeRiskManagerTest, DoesNotDoubleCountEarlierFills) {
    Scenario s;
    s.limits.maxLongPosition = 100;
    s.account.applyFill(Side::Buy, 10, 90);
    s.progress = {90, 900};
    EXPECT_TRUE(s.submit({{10, 10}}).approved());
}

TEST(PreTradeRiskManagerTest, ChildUsesRequestedSharesBeforeDepth) {
    Scenario s;
    s.limits.maxLongPosition = 9;
    s.limits.maxChildNotionalCents = 1;
    const auto result = s.submit({{10, 1}});
    expectReason(result, Reason::LongPositionExceeded);
    EXPECT_EQ(result.childAttempt(), 3U);
}

TEST(PreTradeRiskManagerTest, ChildQuantityPrecedesPosition) {
    Scenario s;
    s.limits.maxChildQuantity = 9;
    s.limits.maxLongPosition = 0;
    expectReason(s.submit({}), Reason::ChildQuantityExceeded);
}

TEST(PreTradeRiskManagerTest, RejectedSellLeavesAccountUnchanged) {
    Scenario s;
    s.parent.side = s.child.side = Side::Sell;
    s.limits.allowShortSelling = false;
    s.account.applyFill(Side::Buy, 100, 4);
    const auto before = s.account.snapshot(101);
    expectReason(s.submit({{100, 10}}), Reason::ShortSellingDisabled);
    EXPECT_EQ(s.account.position(), before.position);
    EXPECT_EQ(s.account.cashCents(), before.cashCents);
    EXPECT_EQ(s.account.averageEntryCents(), before.averageEntryCents);
    EXPECT_EQ(s.account.realizedPnlCents(), before.realizedPnlCents);
}

TEST(PreTradeRiskManagerTest, LongOverflowIsRejectedBeforeAddition) {
    Scenario s;
    s.account.applyFill(Side::Buy, 1, maximum - 1);
    EXPECT_TRUE(admit(s, Side::Buy, 1).approved());
    expectReason(admit(s, Side::Buy, 2), Reason::ArithmeticOverflow);
}

TEST(PreTradeRiskManagerTest, MinimumPositionHasNoSignedMagnitude) {
    Scenario s;
    s.account.applyFill(Side::Sell, 1, maximum);
    s.limits.maxShortPosition = maximum;
    const auto result = admit(s, Side::Sell, 1);
    expectReason(result, Reason::ShortPositionExceeded);
    const auto rejection = result.rejection();
    ASSERT_TRUE(rejection.has_value());
    EXPECT_FALSE(rejection->measured.has_value());
    EXPECT_EQ(rejection->allowed, maximum);
    expectReason(admit(s, Side::Sell, 2), Reason::ArithmeticOverflow);
}

TEST(PreTradeRiskManagerTest, CanReduceMinimumSignedPosition) {
    Scenario s;
    s.account.applyFill(Side::Buy, 3, 1);
    s.account.applyFill(Side::Sell, 1, maximum);
    s.account.applyFill(Side::Sell, 1, 2);
    EXPECT_EQ(s.account.position(), std::numeric_limits<Quantity>::min());
    s.limits.allowShortSelling = false;
    EXPECT_TRUE(admit(s, Side::Buy, 1).approved());
    expectReason(admit(s, Side::Sell, 1), Reason::ArithmeticOverflow);
}

TEST(PreTradeRiskManagerTest, ExposureRequiresPositiveMark) {
    Scenario s;
    s.limits.maxGrossExposureCents = 1000;
    expectReason(admit(s, Side::Buy, 1), Reason::MissingRiskPrice);
    expectReason(s.submit({}), Reason::MissingRiskPrice);
    for (Price mark : {0, -1}) {
        s.mark = mark;
        expectReason(s.submit({}), Reason::InvalidRiskPrice);
        expectReason(PreTradeRiskManager{s.limits}.evaluateParent(
            s.parent, s.account, mark), Reason::InvalidRiskPrice);
    }
}

TEST(PreTradeRiskManagerTest, ParentExposureIncludesOpeningPosition) {
    Scenario s;
    s.account.applyFill(Side::Buy, 1, 5);
    s.limits.maxGrossExposureCents = 10500;
    const PreTradeRiskManager manager{s.limits};
    EXPECT_TRUE(manager.evaluateParent(s.parent, s.account, 100).approved());
    expectReason(manager.evaluateParent(s.parent, s.account, 101),
                 Reason::GrossExposureExceeded);
}

TEST(PreTradeRiskManagerTest, RevaluesRequestedChildDespitePartialDepth) {
    Scenario s;
    s.limits.maxGrossExposureCents = 1000;
    s.mark = 100;
    EXPECT_TRUE(s.submit({{99, 1}}).approved());
    s.mark = 101;
    const auto result = s.submit({{99, 1}});
    expectReason(result, Reason::GrossExposureExceeded);
    const auto detail = result.rejection();
    ASSERT_TRUE(detail.has_value());
    EXPECT_EQ(detail->measured, 1010);
    EXPECT_EQ(detail->allowed, 1000);
}

TEST(PreTradeRiskManagerTest, ShortExposureUsesAbsoluteInventory) {
    Scenario s;
    s.parent.side = s.child.side = Side::Sell;
    s.mark = 100;
    s.limits.maxGrossExposureCents = 999;
    expectReason(s.submit({}), Reason::GrossExposureExceeded);
}

TEST(PreTradeRiskManagerTest, GrossBreachRequiresStrictReduction) {
    Scenario s;
    s.account.applyFill(Side::Sell, 1, 5);
    s.mark = 100;
    s.limits.maxGrossExposureCents = 100;
    s.child.quantity = 9;
    EXPECT_TRUE(s.submit({}).approved());
    s.child.quantity = 10;
    expectReason(s.submit({}), Reason::GrossExposureExceeded);
    s.child.quantity = 11;
    expectReason(s.submit({}), Reason::GrossExposureExceeded);
}

TEST(PreTradeRiskManagerTest, ZeroExposureCapAllowsClosingPosition) {
    Scenario s;
    s.mark = 1;
    s.limits.maxGrossExposureCents = 0;
    expectReason(s.submit({}), Reason::GrossExposureExceeded);
    s.account.applyFill(Side::Sell, 1, 10);
    EXPECT_TRUE(s.submit({}).approved());
}

TEST(PreTradeRiskManagerTest, ExposureHandlesMaximumAndOverflow) {
    Scenario s;
    s.mark = maximum;
    s.limits.maxGrossExposureCents = maximum;
    s.child.quantity = 1;
    EXPECT_TRUE(s.submit({}).approved());
    s.child.quantity = 2;
    expectReason(s.submit({}), Reason::ArithmeticOverflow);
}

TEST(PreTradeRiskManagerTest, OversizedExposureCanStillBeReduced) {
    Scenario s;
    s.account.applyFill(Side::Sell, 1, maximum);
    s.mark = 10;
    s.limits.maxGrossExposureCents = 0;
    EXPECT_TRUE(s.submit({}).approved());
}

TEST(PreTradeRiskManagerTest, MultiLevelCashMatchesPortfolioReplay) {
    Scenario s;
    s.account = Portfolio{1004};
    s.limits.enforceCashBuyingPower = true;
    EXPECT_TRUE(s.submit({{100, 6}, {101, 4}}).approved());
    auto replay = s.account;
    replay.applyFill(Side::Buy, 100, 6);
    replay.applyFill(Side::Buy, 101, 4);
    EXPECT_EQ(replay.cashCents(), 0);
    EXPECT_EQ(replay.position(), 10);
    EXPECT_EQ(s.account.cashCents(), 1004);
    EXPECT_EQ(s.account.position(), 0);
}

TEST(PreTradeRiskManagerTest, OneCentShortPreservesAccount) {
    Scenario s;
    s.account = Portfolio{1003};
    s.limits.enforceCashBuyingPower = true;
    const auto result = s.submit({{100, 6}, {101, 4}});
    expectReason(result, Reason::InsufficientCash);
    const auto detail = result.rejection();
    ASSERT_TRUE(detail.has_value());
    EXPECT_EQ(detail->measured, 1004);
    EXPECT_EQ(detail->allowed, 1003);
    EXPECT_EQ(s.account.cashCents(), 1003);
    EXPECT_EQ(s.account.position(), 0);
}

TEST(PreTradeRiskManagerTest, PartialSweepUsesOnlyExecutableCash) {
    Scenario s;
    s.account = Portfolio{200};
    s.limits.enforceCashBuyingPower = true;
    EXPECT_TRUE(s.submit({{100, 2}}).approved());
    expectReason(s.submit({{100, 3}}), Reason::InsufficientCash);
}

TEST(PreTradeRiskManagerTest, SaleImprovesNegativeCash) {
    Scenario s;
    s.account.applyFill(Side::Buy, 100, 5);
    s.limits.enforceCashBuyingPower = true;
    EXPECT_TRUE(s.submit({}).approved());
    expectReason(s.submit({{1, 1}}), Reason::InsufficientCash);
    s.child.side = s.parent.side = Side::Sell;
    EXPECT_TRUE(s.submit({{1, 1}}).approved());
}

TEST(PreTradeRiskManagerTest, CoverRequiresCashEvenWhenExposureFalls) {
    Scenario s;
    s.account.applyFill(Side::Sell, 10, 10);
    s.mark = 11;
    s.limits.maxGrossExposureCents = 0;
    s.limits.enforceCashBuyingPower = true;
    expectReason(s.submit({{11, 10}}), Reason::InsufficientCash);
}

TEST(PreTradeRiskManagerTest, CashChecksBothIntegerBoundaries) {
    Scenario s;
    s.account = Portfolio{maximum};
    s.parent.side = s.child.side = Side::Sell;
    expectReason(s.submit({{1, 1}}), Reason::ArithmeticOverflow);
    s.account = Portfolio{0};
    s.account.applyFill(Side::Buy, maximum, 1);
    s.parent.side = s.child.side = Side::Buy;
    EXPECT_TRUE(s.submit({{1, 1}}).approved());
    expectReason(s.submit({{2, 1}}), Reason::ArithmeticOverflow);
}

TEST(PreTradeRiskManagerTest, NotionalThenExposureThenCash) {
    Scenario s;
    s.mark = 100;
    s.limits.maxChildNotionalCents = 0;
    s.limits.maxGrossExposureCents = 0;
    s.limits.enforceCashBuyingPower = true;
    expectReason(s.submit({{100, 1}}), Reason::ChildNotionalExceeded);
    s.limits.maxChildNotionalCents.reset();
    expectReason(s.submit({{100, 1}}), Reason::GrossExposureExceeded);
    s.limits.maxGrossExposureCents.reset();
    expectReason(s.submit({{100, 1}}), Reason::InsufficientCash);
}

} // namespace
} // namespace riskbook
