#include "riskbook/PreTradeRiskManager.hpp"

#include <gtest/gtest.h>

#include <cstdlib>
#include <initializer_list>
#include <limits>

namespace riskbook {
namespace {

using Failure = RiskRejectionReason;

struct Interaction {
    RiskLimits limits{};
    Portfolio account{0};
    ParentOrder parent{7, Side::Buy, 10};
    ScheduledOrder child{7, 0, Side::Buy, 4, 0};
    ParentProgress progress{};
    std::optional<Price> mark{10};

    RiskDecision submit(std::initializer_list<PreviewFill> fills) const {
        return PreTradeRiskManager{limits}.evaluateChild(
            parent, child, 1, progress, account,
            std::span<const PreviewFill>{fills.begin(), fills.size()}, mark);
    }
};

void checkFailure(const RiskDecision& result, Failure expected) {
    const auto detail = result.rejection();
    ASSERT_TRUE(detail.has_value());
    EXPECT_EQ(detail->reason, expected);
}

TEST(RiskInteractionTest, MalformedSweepPrecedesChildLimit) {
    Interaction x;
    x.limits.maxChildQuantity = 3;
    checkFailure(x.submit({{10, 3}, {10, 2}}), Failure::InvalidRequest);
    checkFailure(x.submit({{10, 4}}), Failure::ChildQuantityExceeded);
}

TEST(RiskInteractionTest, InvalidFillCountPrecedesMissingMark) {
    Interaction x;
    x.limits.maxGrossExposureCents = 0;
    x.mark.reset();
    checkFailure(x.submit({{10, 0}}), Failure::InvalidRequest);
    checkFailure(x.submit({{10, 1}}), Failure::MissingRiskPrice);
}

TEST(RiskInteractionTest, ParentQuantityPrecedesPositionAndExposure) {
    Interaction x;
    x.limits.maxParentQuantity = 9;
    x.limits.maxLongPosition = 0;
    x.limits.maxGrossExposureCents = 0;
    checkFailure(x.submit({}), Failure::ParentQuantityExceeded);
    x.limits.maxParentQuantity = 10;
    checkFailure(x.submit({}), Failure::LongPositionExceeded);
}

TEST(RiskInteractionTest, ReversalCannotBypassShortBan) {
    Interaction x;
    x.account.applyFill(Side::Buy, 10, 3);
    x.parent.side = x.child.side = Side::Sell;
    x.limits.allowShortSelling = false;
    x.limits.maxGrossExposureCents = 0;
    checkFailure(x.submit({{10, 4}}), Failure::ShortSellingDisabled);
    x.child.quantity = 3;
    EXPECT_TRUE(x.submit({{10, 3}}).approved());
}

TEST(RiskInteractionTest, ReductionStillConsumesParentBudget) {
    Interaction x;
    x.account.applyFill(Side::Sell, 10, 10);
    x.account.applyFill(Side::Buy, 10, 2);
    x.progress = {2, 20};
    x.limits.maxShortPosition = 1;
    x.limits.maxGrossExposureCents = 10;
    x.limits.maxParentNotionalCents = 59;
    checkFailure(x.submit({{10, 4}}), Failure::ParentNotionalExceeded);
    x.limits.maxParentNotionalCents = 60;
    EXPECT_TRUE(x.submit({{10, 4}}).approved());
}

TEST(RiskInteractionTest, IncreasingMarkCanStopLaterSlice) {
    Interaction x;
    x.limits.maxGrossExposureCents = 100;
    const PreTradeRiskManager manager{x.limits};
    EXPECT_TRUE(manager.evaluateParent(x.parent, x.account, x.mark).approved());
    EXPECT_TRUE(x.submit({{10, 4}}).approved());
    x.account.applyFill(Side::Buy, 10, 4);
    x.progress = {4, 40};
    x.child.sliceIndex = 1;
    x.mark = 13;
    checkFailure(x.submit({{10, 4}}), Failure::GrossExposureExceeded);
    EXPECT_EQ(x.account.position(), 4);
}

TEST(RiskInteractionTest, PartialRetryDebitsActualCostOnce) {
    Interaction x;
    x.account = Portfolio{40};
    x.limits.enforceCashBuyingPower = true;
    x.limits.maxParentNotionalCents = 40;
    EXPECT_TRUE(x.submit({{10, 2}}).approved());
    x.account.applyFill(Side::Buy, 10, 2);
    x.progress = {2, 20};
    x.child.quantity = 2;
    for (int i = 0; i < 3; ++i) {
        checkFailure(x.submit({{10, 1}, {11, 1}}), Failure::ParentNotionalExceeded);
        EXPECT_TRUE(x.submit({{10, 2}}).approved());
    }
    EXPECT_EQ(x.account.cashCents(), 20);
    EXPECT_EQ(x.account.position(), 2);
}

TEST(RiskInteractionTest, OverflowPrecedesMonetaryLimits) {
    Interaction x;
    x.limits.enforceCashBuyingPower = true;
    x.limits.maxChildNotionalCents = 0;
    x.limits.maxGrossExposureCents = 0;
    checkFailure(x.submit({{std::numeric_limits<Price>::max(), 2}}),
                 Failure::ArithmeticOverflow);
}

TEST(RiskInteractionTest, SmallDomainMatchesIndependentRulesAndReplay) {
    // Small values keep the reference arithmetic exact. At one cent per
    // opening share, starting cash of four also produces negative balances.
    int cases = 0;
    for (Quantity held = -5; held <= 5; ++held) {
        for (Side side : {Side::Buy, Side::Sell}) {
            for (Quantity request = 1; request <= 6; ++request) {
                for (Quantity fill = 0; fill <= request; ++fill) {
                    for (bool shorts : {false, true}) {
                        Interaction x;
                        x.account = Portfolio{4};
                        if (held != 0) {
                            x.account.applyFill(held > 0 ? Side::Buy : Side::Sell,
                                                1, std::abs(held));
                        }
                        x.child.side = x.parent.side = side;
                        x.child.quantity = request;
                        x.mark = 2;
                        x.limits.maxLongPosition = 4;
                        x.limits.maxShortPosition = 2;
                        x.limits.allowShortSelling = shorts;
                        x.limits.maxGrossExposureCents = 6;
                        x.limits.maxChildNotionalCents = 8;
                        x.limits.enforceCashBuyingPower = true;

                        const int sign = side == Side::Buy ? 1 : -1;
                        const auto target = held + sign * request;
                        const auto cash = 4 - held;
                        const auto cost = 2 * fill;
                        const bool positionOk = sign > 0 ? target <= 4
                                                         : target >= (shorts ? -2 : 0);
                        const bool exposureOk = std::abs(target) <= 3 ||
                                                std::abs(target) < std::abs(held);
                        const bool funded = sign < 0 || !fill || cash >= cost;
                        const bool expected = positionOk && exposureOk &&
                                              cost <= 8 && funded;
                        const auto result = fill ? x.submit({{2, fill}}) : x.submit({});
                        EXPECT_EQ(result.approved(), expected);
                        EXPECT_EQ(x.account.position(), held);
                        EXPECT_EQ(x.account.cashCents(), cash);
                        if (expected && fill) {
                            auto replay = x.account;
                            replay.applyFill(side, 2, fill);
                            EXPECT_EQ(replay.position(), held + sign * fill);
                            EXPECT_EQ(replay.cashCents(), cash - sign * cost);
                        }
                        ++cases;
                    }
                }
            }
        }
    }
    EXPECT_EQ(cases, 1188);
}

} // namespace
} // namespace riskbook
