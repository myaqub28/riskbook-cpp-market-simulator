#include "riskbook/RiskDecision.hpp"

#include <gtest/gtest.h>

#include <limits>

namespace riskbook {

TEST(RiskDecisionTest, ApprovedParentHasNoAttemptOrRejection) {
    const auto decision = RiskDecision::parent(42);
    EXPECT_TRUE(decision.approved());
    EXPECT_EQ(decision.parentId(), 42U);
    EXPECT_FALSE(decision.childAttempt().has_value());
    EXPECT_FALSE(decision.rejection().has_value());
}

TEST(RiskDecisionTest, ZeroAttemptStillIdentifiesAChild) {
    const auto decision = RiskDecision::child(42, 0);
    EXPECT_TRUE(decision.approved());
    EXPECT_EQ(decision.childAttempt(), 0U);
    EXPECT_FALSE(decision.rejection().has_value());
}

TEST(RiskDecisionTest, RejectedParentRetainsInvalidId) {
    const auto decision = RiskDecision::parent(
        0, RiskRejection{RiskRejectionReason::InvalidRequest}
    );
    EXPECT_FALSE(decision.approved());
    EXPECT_EQ(decision.parentId(), 0U);
    EXPECT_FALSE(decision.childAttempt().has_value());
    ASSERT_TRUE(decision.rejection().has_value());
    EXPECT_EQ(decision.rejection()->reason, RiskRejectionReason::InvalidRequest);
}

TEST(RiskDecisionTest, RejectedChildRetainsDiagnosticsAndZeroLimit) {
    const auto decision = RiskDecision::child(
        17, 2, RiskRejection{RiskRejectionReason::ChildQuantityExceeded, 25, 0}
    );
    EXPECT_FALSE(decision.approved());
    EXPECT_EQ(decision.parentId(), 17U);
    EXPECT_EQ(decision.childAttempt(), 2U);
    const auto rejection = decision.rejection();
    ASSERT_TRUE(rejection.has_value());
    EXPECT_EQ(rejection->reason, RiskRejectionReason::ChildQuantityExceeded);
    EXPECT_EQ(rejection->measured, 25);
    EXPECT_EQ(rejection->allowed, 0);
}

TEST(RiskDecisionTest, OverflowDoesNotInventFinancialValues) {
    const auto decision = RiskDecision::child(
        1, 3, RiskRejection{RiskRejectionReason::ArithmeticOverflow}
    );
    const auto rejection = decision.rejection();
    ASSERT_TRUE(rejection.has_value());
    EXPECT_FALSE(rejection->measured.has_value());
    EXPECT_FALSE(rejection->allowed.has_value());
}

TEST(RiskDecisionTest, PreservesFullWidthIdentifiers) {
    constexpr auto id = std::numeric_limits<OrderId>::max();
    constexpr auto attempt = std::numeric_limits<SequenceNumber>::max();
    const auto decision = RiskDecision::child(id, attempt);
    EXPECT_EQ(decision.parentId(), id);
    EXPECT_EQ(decision.childAttempt(), attempt);
}

} // namespace riskbook
