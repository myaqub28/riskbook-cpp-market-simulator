#include "riskbook/RiskLimits.hpp"

#include <gtest/gtest.h>

#include <limits>

namespace riskbook {

TEST(RiskLimitsTest, DefaultsAreValidAndUnrestricted) {
    const RiskLimits limits;
    EXPECT_TRUE(limits.isValid());
    EXPECT_TRUE(limits.unrestricted());
    EXPECT_FALSE(limits.effectiveShortLimit().has_value());
}

namespace {

void checkCap(std::optional<std::int64_t> RiskLimits::*member) {
    RiskLimits limits;
    auto& cap = limits.*member;
    cap = -1;
    EXPECT_FALSE(limits.isValid());
    EXPECT_FALSE(limits.unrestricted());
    cap = 0;
    EXPECT_TRUE(limits.isValid());
    EXPECT_FALSE(limits.unrestricted());
    cap = std::numeric_limits<std::int64_t>::max();
    EXPECT_TRUE(limits.isValid());
    cap.reset();
    EXPECT_TRUE(limits.unrestricted());
}

} // namespace

TEST(RiskLimitsTest, ChecksMaxParentQuantityBoundaries) {
    checkCap(&RiskLimits::maxParentQuantity);
}

TEST(RiskLimitsTest, ChecksMaxChildQuantityBoundaries) {
    checkCap(&RiskLimits::maxChildQuantity);
}

TEST(RiskLimitsTest, ChecksMaxLongPositionBoundaries) {
    checkCap(&RiskLimits::maxLongPosition);
}

TEST(RiskLimitsTest, ChecksMaxShortPositionBoundaries) {
    checkCap(&RiskLimits::maxShortPosition);
}

TEST(RiskLimitsTest, ChecksMaxParentNotionalCentsBoundaries) {
    checkCap(&RiskLimits::maxParentNotionalCents);
}

TEST(RiskLimitsTest, ChecksMaxChildNotionalCentsBoundaries) {
    checkCap(&RiskLimits::maxChildNotionalCents);
}

TEST(RiskLimitsTest, ChecksMaxGrossExposureCentsBoundaries) {
    checkCap(&RiskLimits::maxGrossExposureCents);
}

TEST(RiskLimitsTest, CashEnforcementIsIndependent) {
    RiskLimits limits;
    limits.enforceCashBuyingPower = true;
    EXPECT_TRUE(limits.isValid());
    EXPECT_FALSE(limits.unrestricted());
    EXPECT_FALSE(limits.effectiveShortLimit().has_value());
}

TEST(RiskLimitsTest, ShortPermissionOverridesWithoutErasingCap) {
    RiskLimits limits;
    limits.allowShortSelling = false;
    EXPECT_FALSE(limits.unrestricted());
    EXPECT_EQ(limits.effectiveShortLimit(), 0);
    limits.maxShortPosition = 50;
    EXPECT_EQ(limits.effectiveShortLimit(), 0);
    limits.allowShortSelling = true;
    EXPECT_EQ(limits.effectiveShortLimit(), 50);
}

TEST(RiskLimitsTest, DisabledShortSellingDoesNotHideInvalidCap) {
    RiskLimits limits;
    limits.maxShortPosition = -1;
    limits.allowShortSelling = false;
    EXPECT_FALSE(limits.isValid());
}

} // namespace riskbook
