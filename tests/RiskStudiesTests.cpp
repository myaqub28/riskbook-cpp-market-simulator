#include "riskbook/RiskStudies.hpp"

#include <gtest/gtest.h>

#include <map>
#include <set>
#include <stdexcept>

namespace riskbook {
namespace {

RiskExperimentConfig riskSettingByName(const std::string& study, const std::string& name) {
    for (const auto& row : riskStudySettings()) {
        if (row.study == study && row.setting == name) return row.config;
    }
    throw std::logic_error("Missing risk study setting");
}

TEST(RiskStudiesTest, UniqueValidDesignKeys) {
    std::map<std::string, std::set<std::string>> keys;
    for (const auto& row : riskStudySettings()) {
        EXPECT_TRUE(row.config.isValid());
        EXPECT_TRUE(keys[row.study].insert(row.setting).second);
    }
    EXPECT_EQ(keys.size(), 5U);
    for (const auto* name : {"child-quantity", "child-notional", "cash", "exposure"}) {
        EXPECT_EQ(keys[name].size(), 10U);
        EXPECT_TRUE(riskSettingByName(name, "unrestricted").limits.unrestricted());
    }
    EXPECT_EQ(keys["combined"].size(), 8U);
    EXPECT_EQ(riskFirstSeed, 1U);
    EXPECT_EQ(riskLastSeed, 100U);
}

TEST(RiskStudiesTest, PreservesHistoricalMarketAndSchedule) {
    for (const auto& row : riskStudySettings()) {
        const auto& e = row.config.strategy.execution;
        EXPECT_EQ(e.side, Side::Buy);
        EXPECT_EQ(e.parentQuantity, 10000);
        EXPECT_EQ(e.market.referencePrice, 10000);
        EXPECT_EQ(e.market.arrivalRate, 100.0);
        EXPECT_EQ(e.warmupSeconds, 60.0);
        EXPECT_EQ(e.executionSeconds, 120.0);
        EXPECT_EQ(e.twapSlices, 12U);
        EXPECT_EQ(row.config.strategy.participationBps, 1000);
        EXPECT_EQ(row.config.strategy.povObservations, 12U);
    }
}

TEST(RiskStudiesTest, TwapBoundaryIsInclusive) {
    const auto below = RiskExperiment{riskSettingByName("child-quantity", "shares-833")}.run(42);
    const auto at = RiskExperiment{riskSettingByName("child-quantity", "shares-834")}.run(42);
    EXPECT_EQ(below.twap.summary.outcome, RiskOutcome::ChildRejected);
    EXPECT_EQ(below.twap.summary.executedQuantity, 0);
    EXPECT_EQ(at.twap.summary.outcome, RiskOutcome::Completed);
}

TEST(RiskStudiesTest, MoneySettingsUseCents) {
    const auto child = riskSettingByName("child-notional", "usd-83400");
    EXPECT_EQ(child.limits.maxChildNotionalCents, 8340000);
    const auto cash = riskSettingByName("cash", "usd-1000500");
    EXPECT_EQ(cash.openingCashCents, 100050000);
    EXPECT_TRUE(cash.limits.enforceCashBuyingPower);
    const auto gross = riskSettingByName("exposure", "gross-usd-1000100");
    EXPECT_EQ(gross.limits.maxGrossExposureCents, 100010000);
}

TEST(RiskStudiesTest, SingleControlsAreIsolated) {
    for (const auto& row : riskStudySettings()) {
        if (row.study == "combined") continue;
        auto limits = row.config.limits;
        if (row.study == "child-quantity") limits.maxChildQuantity.reset();
        if (row.study == "child-notional") limits.maxChildNotionalCents.reset();
        if (row.study == "cash") limits.enforceCashBuyingPower = false;
        if (row.study == "exposure") {
            EXPECT_FALSE(limits.maxLongPosition && limits.maxGrossExposureCents);
            limits.maxLongPosition.reset();
            limits.maxGrossExposureCents.reset();
        }
        EXPECT_TRUE(limits.unrestricted());
        if (row.study != "cash") {
            EXPECT_EQ(row.config.openingCashCents, 200000000);
        }
    }
}

TEST(RiskStudiesTest, FactorialCoversEveryCombinationAtFixedCash) {
    std::set<int> cells;
    for (const auto& row : riskStudySettings()) {
        if (row.study != "combined") continue;
        EXPECT_EQ(row.config.openingCashCents, 75000000);
        const auto& limits = row.config.limits;
        if (limits.maxChildQuantity) {
            EXPECT_EQ(limits.maxChildQuantity, 1350);
        }
        if (limits.maxGrossExposureCents) {
            EXPECT_EQ(limits.maxGrossExposureCents, 100000000);
        }
        const int mask = (limits.maxChildQuantity ? 4 : 0) +
                         (limits.enforceCashBuyingPower ? 2 : 0) +
                         (limits.maxGrossExposureCents ? 1 : 0);
        EXPECT_TRUE(cells.insert(mask).second);
    }
    EXPECT_EQ(cells.size(), 8U);
}

} // namespace
} // namespace riskbook
