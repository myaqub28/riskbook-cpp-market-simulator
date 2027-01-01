#include "riskbook/RiskExperiment.hpp"

#include <gtest/gtest.h>

#include <stdexcept>

namespace riskbook {
namespace {

TEST(RiskExperimentTest, RejectsInvalidSettings) {
    RiskExperimentConfig config;
    config.openingCashCents = -1;
    EXPECT_THROW((void)RiskExperiment{config}, std::invalid_argument);
    config.openingCashCents = 0;
    config.limits.maxChildQuantity = -1;
    EXPECT_THROW((void)RiskExperiment{config}, std::invalid_argument);
    config.limits = {};
    config.strategy.povObservations = 0;
    EXPECT_THROW((void)RiskExperiment{config}, std::invalid_argument);
}

void checkUnrestrictedRisk(Side side) {
    RiskExperimentConfig config;
    config.strategy.execution.side = side;
    const auto reference = StrategyExperiment{config.strategy}.runReports(17);
    const auto actual = RiskExperiment{config}.run(17);
    EXPECT_EQ(actual.seed, 17U);
    auto check = [&](const RiskObservation& row, const ExecutionReport& report) {
        const auto expected = ExecutionMetrics::calculate(report);
        ASSERT_TRUE(row.metrics.has_value());
        EXPECT_FALSE(row.summary.rejection.has_value());
        EXPECT_EQ(row.metrics->executionCostBps, expected.executionCostBps);
        EXPECT_EQ(row.metrics->implementationShortfallBps, expected.implementationShortfallBps);
        EXPECT_EQ(row.summary.executedQuantity, expected.executedQuantity);
        EXPECT_EQ(row.summary.submittedChildren, report.executions.size());
        std::int64_t cents = 0;
        for (const auto& child : report.executions) {
            for (const auto& trade : child.result.trades()) {
                cents += trade.price * trade.quantity;
            }
        }
        EXPECT_EQ(row.executedNotionalCents, cents);
        ASSERT_TRUE(row.summary.terminal.has_value());
        EXPECT_EQ(row.summary.terminal->cashCents,
                  config.openingCashCents + (side == Side::Buy ? -cents : cents));
    };
    check(actual.immediate, reference.immediate);
    check(actual.twap, reference.twap);
    check(actual.pov, reference.pov);
}

TEST(RiskExperimentTest, MatchesBuyReference) {
    checkUnrestrictedRisk(Side::Buy);
}

TEST(RiskExperimentTest, MatchesSellReference) {
    checkUnrestrictedRisk(Side::Sell);
}

TEST(RiskExperimentTest, PositionDenialHasNoBenchmark) {
    RiskExperimentConfig config;
    config.limits.maxLongPosition = 7500;
    const auto run = RiskExperiment{config}.run(42);
    for (const auto* row : {&run.immediate, &run.twap, &run.pov}) {
        EXPECT_EQ(row->summary.outcome, RiskOutcome::ParentRejected);
        EXPECT_FALSE(row->metrics.has_value());
        EXPECT_FALSE(row->summary.terminal.has_value());
        EXPECT_EQ(row->executedNotionalCents, 0);
    }
}

TEST(RiskExperimentTest, ChildLimitSeparatesSchedules) {
    RiskExperimentConfig config;
    config.limits.maxChildQuantity = 1000;
    const auto run = RiskExperiment{config}.run(42);
    EXPECT_EQ(run.immediate.summary.outcome, RiskOutcome::ChildRejected);
    EXPECT_EQ(run.twap.summary.outcome, RiskOutcome::Completed);
    EXPECT_EQ(run.twap.summary.executedQuantity, 10000);
    ASSERT_TRUE(run.immediate.metrics.has_value());
    EXPECT_EQ(run.immediate.executedNotionalCents, 0);
    EXPECT_FALSE(run.immediate.metrics->averageExecutionPrice.has_value());
}

TEST(RiskExperimentTest, ZeroCashIsIndependentForEachStrategy) {
    RiskExperimentConfig config;
    config.openingCashCents = 0;
    config.limits.enforceCashBuyingPower = true;
    const auto run = RiskExperiment{config}.run(42);
    for (const auto* row : {&run.immediate, &run.twap, &run.pov}) {
        EXPECT_EQ(row->summary.outcome, RiskOutcome::ChildRejected);
        ASSERT_TRUE(row->summary.rejection.has_value());
        EXPECT_EQ(row->summary.rejection->rejection().value().reason,
                  RiskRejectionReason::InsufficientCash);
        EXPECT_EQ(row->summary.executedQuantity, 0);
    }
}

TEST(RiskExperimentTest, RepeatingSeedResetsAllAccounts) {
    RiskExperimentConfig config;
    config.limits.maxParentNotionalCents = 50000000;
    const RiskExperiment experiment{config};
    const auto a = experiment.run(42);
    const auto b = experiment.run(42);
    EXPECT_TRUE(a.twap.summary.executedQuantity > 0);
    EXPECT_EQ(a.twap.summary.outcome, RiskOutcome::ChildRejected);
    EXPECT_EQ(a.twap.executedNotionalCents, b.twap.executedNotionalCents);
    EXPECT_EQ(a.pov.summary.executedQuantity, b.pov.summary.executedQuantity);
    EXPECT_EQ(a.immediate.summary.outcome, b.immediate.summary.outcome);
    EXPECT_TRUE(a.pov.executedNotionalCents <= 50000000);
}

} // namespace
} // namespace riskbook
