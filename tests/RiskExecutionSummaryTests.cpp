#include "riskbook/RiskExecutionSummary.hpp"
#include "riskbook/TwapExecutor.hpp"

#include <gtest/gtest.h>

namespace riskbook {
namespace {

constexpr ParentOrder summaryParent{10, Side::Buy, 20};

RiskExecutionResult runSummaryCase(RiskLimits limits = {}) {
    SimulationConfig config;
    config.referencePrice = 100;
    config.maxPriceOffset = 0;
    config.minQuantity = config.maxQuantity = 5;
    config.buyProbability = 0.0;
    config.marketOrderProbability = config.cancellationProbability = 0;
    MarketSimulator sim{config};
    return TwapExecutor{TwapStrategy{4, 4}}.executeWithRisk(
        sim, summaryParent, 1, Portfolio{1000}, PreTradeRiskManager{limits});
}

TEST(RiskExecutionSummaryTest, ReportsCompletion) {
    const auto s = summarizeRiskExecution(summaryParent, runSummaryCase());
    EXPECT_EQ(s.outcome, RiskOutcome::Completed);
    EXPECT_EQ(s.submittedChildren, 4U);
    EXPECT_EQ(s.executedQuantity, 20);
    EXPECT_EQ(s.remainingQuantity, 0);
    EXPECT_EQ(s.fillRate, 1.0);
    EXPECT_FALSE(s.rejection.has_value());
}

TEST(RiskExecutionSummaryTest, ParentDenialPreservesLimits) {
    RiskLimits limits;
    limits.maxParentQuantity = 19;
    const auto s = summarizeRiskExecution(summaryParent, runSummaryCase(limits));
    EXPECT_EQ(s.outcome, RiskOutcome::ParentRejected);
    EXPECT_EQ(s.remainingQuantity, 20);
    EXPECT_EQ(s.fillRate, 0.0);
    EXPECT_FALSE(s.terminal.has_value());
    ASSERT_TRUE(s.rejection.has_value());
    const auto detail = s.rejection->rejection();
    ASSERT_TRUE(detail.has_value());
    EXPECT_EQ(detail->measured, 20);
    EXPECT_EQ(detail->allowed, 19);
}

TEST(RiskExecutionSummaryTest, InvalidRequestHasNoRate) {
    const ParentOrder invalid{10, Side::Buy, 0};
    const auto decision = RiskDecision::parent(10, RiskRejection{});
    const auto s = summarizeRiskExecution(invalid, {std::nullopt, decision, std::nullopt});
    EXPECT_FALSE(s.fillRate.has_value());
    EXPECT_FALSE(s.remainingQuantity.has_value());
}

TEST(RiskExecutionSummaryTest, FirstDenialIsNotASubmission) {
    RiskLimits limits;
    limits.maxChildQuantity = 4;
    const auto s = summarizeRiskExecution(summaryParent, runSummaryCase(limits));
    EXPECT_EQ(s.outcome, RiskOutcome::ChildRejected);
    EXPECT_EQ(s.submittedChildren, 0U);
    EXPECT_EQ(s.remainingQuantity, 20);
    EXPECT_TRUE(s.terminal.has_value());
}

TEST(RiskExecutionSummaryTest, PreservesFillsBeforeCashDenial) {
    RiskLimits limits;
    limits.enforceCashBuyingPower = true;
    const auto s = summarizeRiskExecution(summaryParent, runSummaryCase(limits));
    EXPECT_EQ(s.outcome, RiskOutcome::ChildRejected);
    EXPECT_EQ(s.submittedChildren, 2U);
    EXPECT_EQ(s.executedQuantity, 10);
    EXPECT_EQ(s.remainingQuantity, 10);
    EXPECT_EQ(s.fillRate, 0.5);
    ASSERT_TRUE(s.terminal.has_value());
    EXPECT_EQ(s.terminal->cashCents, 0);
    EXPECT_EQ(s.terminal->position, 10);
}

TEST(RiskExecutionSummaryTest, NoLiquidityIsNotADenial) {
    MarketSimulator sim{SimulationConfig{}};
    const auto result = TwapExecutor{TwapStrategy{1, 1}}.executeWithRisk(
        sim, summaryParent, 0, Portfolio{1000}, PreTradeRiskManager{{}});
    const auto s = summarizeRiskExecution(summaryParent, result);
    EXPECT_EQ(s.outcome, RiskOutcome::Incomplete);
    EXPECT_EQ(s.submittedChildren, 1U);
    EXPECT_EQ(s.fillRate, 0.0);
    EXPECT_FALSE(s.rejection.has_value());
}

TEST(RiskExecutionSummaryTest, RejectsMissingTerminal) {
    auto result = runSummaryCase();
    result.terminal.reset();
    EXPECT_THROW((void)summarizeRiskExecution(summaryParent, result), std::invalid_argument);
}

TEST(RiskExecutionSummaryTest, RejectsSummaryParentMismatch) {
    auto parent = summaryParent;
    ++parent.id;
    EXPECT_THROW((void)summarizeRiskExecution(parent, runSummaryCase()), std::invalid_argument);
}

TEST(RiskExecutionSummaryTest, RejectsWrongAttempt) {
    RiskLimits limits;
    limits.maxChildQuantity = 4;
    auto result = runSummaryCase(limits);
    result.rejection = RiskDecision::child(10, 1, RiskRejection{});
    EXPECT_THROW((void)summarizeRiskExecution(summaryParent, result), std::invalid_argument);
}

} // namespace
} // namespace riskbook
