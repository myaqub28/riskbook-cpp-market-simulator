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

    RiskDecision submit(std::initializer_list<PreviewFill> fills) const {
        return PreTradeRiskManager{limits}.evaluateChild(
            parent, child, 3, progress,
            std::span<const PreviewFill>{fills.begin(), fills.size()});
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

TEST(PreTradeRiskManagerTest, CannotSilentlyIgnoreAccountControls) {
    RiskLimits limits;
    limits.allowShortSelling = false;
    EXPECT_THROW((void)PreTradeRiskManager{limits}, std::invalid_argument);
}

TEST(PreTradeRiskManagerTest, InvalidParentPrecedesCap) {
    Scenario s;
    s.limits.maxParentQuantity = 0;
    s.parent.id = 0;
    expectReason(PreTradeRiskManager{s.limits}.evaluateParent(s.parent),
                 Reason::InvalidRequest);
}

TEST(PreTradeRiskManagerTest, ParentAcceptsEqualityAndRejectsExcess) {
    Scenario s;
    s.limits.maxParentQuantity = 100;
    const PreTradeRiskManager manager{s.limits};
    EXPECT_TRUE(manager.evaluateParent(s.parent).approved());
    ++s.parent.quantity;
    expectReason(manager.evaluateParent(s.parent), Reason::ParentQuantityExceeded);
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
    EXPECT_TRUE(manager.evaluateChild(s.parent, s.child, 0, {}).approved());
}

TEST(PreTradeRiskManagerTest, UnknownDepthDiffersFromEmptyBook) {
    Scenario s;
    s.limits.maxChildNotionalCents = 0;
    const PreTradeRiskManager manager{s.limits};
    expectReason(manager.evaluateChild(s.parent, s.child, 0, {}),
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

} // namespace
} // namespace riskbook
