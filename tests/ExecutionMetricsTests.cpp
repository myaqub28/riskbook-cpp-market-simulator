#include "riskbook/ExecutionMetrics.hpp"

#include <gtest/gtest.h>

#include <optional>
#include <stdexcept>
#include <utility>

namespace riskbook {
namespace {

ExecutionReport makeReport(
    Side side,
    Quantity quantity
) {
    ExecutionReport report{};

    report.parent = ParentOrder{1, side, quantity};

    report.startTime = 0.0;
    report.endTime = 60.0;

    report.arrivalBid = 9998;
    report.arrivalAsk = 10002;

    return report;
}

void addExecution(
    ExecutionReport& report,
    Quantity requested,
    Quantity filled,
    Price price
) {
    const std::size_t index = report.executions.size();

    const OrderId exchangeId =
        1000 + static_cast<OrderId>(index);

    const ScheduledOrder child{
        report.parent.id,
        index,
        report.parent.side,
        requested,
        static_cast<double>(index)
    };

    const Order order{
        exchangeId,
        report.parent.side,
        requested,
        std::nullopt
    };

    ExecutionResult result{order};

    if (filled > 0) {
        result.recordTrade(
            Trade{
                1,
                exchangeId,
                price,
                filled,
                report.parent.side
            }
        );
    }

    report.executions.push_back(
        StrategyExecution{
            child,
            static_cast<double>(index),
            std::move(result)
        }
    );
}

TEST(ExecutionMetricsTest, RejectsInvalidParent) {
    ExecutionReport report{};

    EXPECT_THROW(
        static_cast<void>(
            ExecutionMetrics::calculate(report)
        ),
        std::invalid_argument
    );
}

TEST(ExecutionMetricsTest, EmptyReportHasZeroFillRate) {
    const auto report = makeReport(Side::Buy, 1000);

    const auto metrics =
        ExecutionMetrics::calculate(report);

    EXPECT_EQ(metrics.requestedQuantity, 1000);
    EXPECT_EQ(metrics.executedQuantity, 0);
    EXPECT_EQ(metrics.unfilledQuantity, 1000);

    EXPECT_DOUBLE_EQ(metrics.fillRate, 0.0);

    EXPECT_FALSE(metrics.averageExecutionPrice.has_value());
    EXPECT_FALSE(metrics.executionCostDollars.has_value());
    EXPECT_FALSE(metrics.executionCostBps.has_value());
}

TEST(ExecutionMetricsTest, CalculatesCompleteFill) {
    auto report = makeReport(Side::Buy, 1000);

    addExecution(report, 1000, 1000, 10000);

    const auto metrics =
        ExecutionMetrics::calculate(report);

    EXPECT_EQ(metrics.executedQuantity, 1000);
    EXPECT_EQ(metrics.unfilledQuantity, 0);

    EXPECT_DOUBLE_EQ(metrics.fillRate, 1.0);
}

TEST(ExecutionMetricsTest, CalculatesPartialFill) {
    auto report = makeReport(Side::Buy, 1000);

    addExecution(report, 1000, 750, 10000);

    const auto metrics =
        ExecutionMetrics::calculate(report);

    EXPECT_EQ(metrics.executedQuantity, 750);
    EXPECT_EQ(metrics.unfilledQuantity, 250);

    EXPECT_DOUBLE_EQ(metrics.fillRate, 0.75);
}

TEST(ExecutionMetricsTest, CountsChildrenAndTrades) {
    auto report = makeReport(Side::Buy, 1000);

    addExecution(report, 300, 300, 10000);
    addExecution(report, 300, 0, 10000);
    addExecution(report, 400, 400, 10002);

    const auto metrics =
        ExecutionMetrics::calculate(report);

    EXPECT_EQ(metrics.childOrderCount, 3u);
    EXPECT_EQ(metrics.tradeCount, 2u);
}

TEST(ExecutionMetricsTest, CalculatesWeightedExecutionPrice) {
    auto report = makeReport(Side::Buy, 1000);

    addExecution(report, 100, 100, 10000);
    addExecution(report, 300, 300, 10002);
    addExecution(report, 600, 600, 10005);

    const auto metrics =
        ExecutionMetrics::calculate(report);

    ASSERT_TRUE(metrics.averageExecutionPrice.has_value());

    EXPECT_NEAR(
        *metrics.averageExecutionPrice,
        100.036,
        1e-10
    );
}

TEST(ExecutionMetricsTest, CalculatesArrivalMidpoint) {
    const auto report = makeReport(Side::Buy, 1000);

    const auto metrics =
        ExecutionMetrics::calculate(report);

    ASSERT_TRUE(metrics.arrivalMidpoint.has_value());

    EXPECT_NEAR(*metrics.arrivalMidpoint, 100.0, 1e-10);
}

TEST(ExecutionMetricsTest, SupportsHalfCentMidpoint) {
    auto report = makeReport(Side::Buy, 1000);

    report.arrivalBid = 9999;
    report.arrivalAsk = 10000;

    const auto metrics =
        ExecutionMetrics::calculate(report);

    ASSERT_TRUE(metrics.arrivalMidpoint.has_value());

    EXPECT_NEAR(*metrics.arrivalMidpoint, 99.995, 1e-10);
}

TEST(ExecutionMetricsTest, CalculatesAdverseBuyCost) {
    auto report = makeReport(Side::Buy, 1000);

    addExecution(report, 1000, 1000, 10005);

    const auto metrics =
        ExecutionMetrics::calculate(report);

    ASSERT_TRUE(metrics.executionCostDollars.has_value());

    EXPECT_NEAR(*metrics.executionCostDollars, 50.0, 1e-9);
}

TEST(ExecutionMetricsTest, CalculatesAdverseSellCost) {
    auto report = makeReport(Side::Sell, 1000);

    addExecution(report, 1000, 1000, 9995);

    const auto metrics =
        ExecutionMetrics::calculate(report);

    ASSERT_TRUE(metrics.executionCostDollars.has_value());

    EXPECT_NEAR(*metrics.executionCostDollars, 50.0, 1e-9);
}

TEST(ExecutionMetricsTest, RecordsFavorableBuyExecution) {
    auto report = makeReport(Side::Buy, 1000);

    addExecution(report, 1000, 1000, 9995);

    const auto metrics =
        ExecutionMetrics::calculate(report);

    ASSERT_TRUE(metrics.executionCostDollars.has_value());

    EXPECT_NEAR(
        *metrics.executionCostDollars,
        -50.0,
        1e-9
    );
}

TEST(ExecutionMetricsTest, RecordsFavorableSellExecution) {
    auto report = makeReport(Side::Sell, 1000);

    addExecution(report, 1000, 1000, 10005);

    const auto metrics =
        ExecutionMetrics::calculate(report);

    ASSERT_TRUE(metrics.executionCostDollars.has_value());

    EXPECT_NEAR(
        *metrics.executionCostDollars,
        -50.0,
        1e-9
    );
}

TEST(ExecutionMetricsTest, CalculatesBasisPoints) {
    auto report = makeReport(Side::Buy, 1000);

    addExecution(report, 1000, 1000, 10003);

    const auto metrics =
        ExecutionMetrics::calculate(report);

    ASSERT_TRUE(metrics.executionCostBps.has_value());

    EXPECT_NEAR(*metrics.executionCostBps, 3.0, 1e-9);
}

TEST(ExecutionMetricsTest, MissingBidLeavesBenchmarkUnavailable) {
    auto report = makeReport(Side::Buy, 100);

    report.arrivalBid = std::nullopt;

    addExecution(report, 100, 100, 10000);

    const auto metrics =
        ExecutionMetrics::calculate(report);

    EXPECT_TRUE(metrics.averageExecutionPrice.has_value());

    EXPECT_FALSE(metrics.arrivalMidpoint.has_value());
    EXPECT_FALSE(metrics.executionCostDollars.has_value());
    EXPECT_FALSE(metrics.executionCostBps.has_value());
}

TEST(ExecutionMetricsTest, MissingAskLeavesBenchmarkUnavailable) {
    auto report = makeReport(Side::Sell, 100);

    report.arrivalAsk = std::nullopt;

    addExecution(report, 100, 100, 10000);

    const auto metrics =
        ExecutionMetrics::calculate(report);

    EXPECT_TRUE(metrics.averageExecutionPrice.has_value());

    EXPECT_FALSE(metrics.arrivalMidpoint.has_value());
    EXPECT_FALSE(metrics.executionCostDollars.has_value());
}

TEST(ExecutionMetricsTest, RejectsExcessScheduledQuantity) {
    auto report = makeReport(Side::Buy, 100);

    addExecution(report, 150, 150, 10000);

    EXPECT_THROW(
        static_cast<void>(
            ExecutionMetrics::calculate(report)
        ),
        std::invalid_argument
    );
}

TEST(ExecutionMetricsTest, RejectsCrossedArrivalMarket) {
    auto report = makeReport(Side::Buy, 100);

    report.arrivalBid = 10010;
    report.arrivalAsk = 10000;

    EXPECT_THROW(
        static_cast<void>(
            ExecutionMetrics::calculate(report)
        ),
        std::invalid_argument
    );
}

TEST(ExecutionMetricsTest, CalculatesCostOnExecutedSharesOnly) {
    auto report = makeReport(Side::Buy, 1000);

    addExecution(report, 1000, 500, 10010);

    const auto metrics =
        ExecutionMetrics::calculate(report);

    ASSERT_TRUE(metrics.executionCostDollars.has_value());

    EXPECT_NEAR(*metrics.executionCostDollars, 50.0, 1e-9);

    EXPECT_DOUBLE_EQ(metrics.fillRate, 0.5);
}

TEST(ExecutionMetricsTest, CalculatesRealizedParticipation) {
    auto report = makeReport(Side::Buy, 1000);

    report.externalTradedVolume = 10000;

    addExecution(report, 1000, 1000, 10000);

    const auto metrics =
        ExecutionMetrics::calculate(report);

    ASSERT_TRUE(metrics.externalTradedVolume.has_value());
    EXPECT_EQ(*metrics.externalTradedVolume, 10000);

    ASSERT_TRUE(
        metrics.realizedParticipationRate.has_value()
    );

    EXPECT_NEAR(
        *metrics.realizedParticipationRate,
        0.10L,
        1e-12L
    );
}

TEST(ExecutionMetricsTest, UsesActualFillsForParticipation) {
    auto report = makeReport(Side::Buy, 1000);

    report.externalTradedVolume = 10000;

    addExecution(report, 1000, 500, 10000);

    const auto metrics =
        ExecutionMetrics::calculate(report);

    ASSERT_TRUE(
        metrics.realizedParticipationRate.has_value()
    );

    EXPECT_NEAR(
        *metrics.realizedParticipationRate,
        0.05L,
        1e-12L
    );
}

TEST(ExecutionMetricsTest, CalculatesZeroParticipation) {
    auto report = makeReport(Side::Buy, 1000);

    report.externalTradedVolume = 10000;

    const auto metrics =
        ExecutionMetrics::calculate(report);

    ASSERT_TRUE(
        metrics.realizedParticipationRate.has_value()
    );

    EXPECT_EQ(
        *metrics.realizedParticipationRate,
        0.0L
    );
}

TEST(ExecutionMetricsTest, MissingVolumeLeavesParticipationUnavailable) {
    auto report = makeReport(Side::Buy, 1000);

    addExecution(report, 1000, 1000, 10000);

    const auto metrics =
        ExecutionMetrics::calculate(report);

    EXPECT_FALSE(metrics.externalTradedVolume.has_value());

    EXPECT_FALSE(
        metrics.realizedParticipationRate.has_value()
    );
}

TEST(ExecutionMetricsTest, ZeroVolumeLeavesParticipationUnavailable) {
    auto report = makeReport(Side::Buy, 1000);

    report.externalTradedVolume = 0;

    addExecution(report, 1000, 1000, 10000);

    const auto metrics =
        ExecutionMetrics::calculate(report);

    ASSERT_TRUE(metrics.externalTradedVolume.has_value());
    EXPECT_EQ(*metrics.externalTradedVolume, 0);

    EXPECT_FALSE(
        metrics.realizedParticipationRate.has_value()
    );
}

TEST(ExecutionMetricsTest, RejectsNegativeExternalVolume) {
    auto report = makeReport(Side::Buy, 1000);

    report.externalTradedVolume = -1;

    EXPECT_THROW(
        static_cast<void>(
            ExecutionMetrics::calculate(report)
        ),
        std::invalid_argument
    );
}

TEST(ExecutionMetricsTest, SupportsParticipationAboveOne) {
    auto report = makeReport(Side::Buy, 2000);

    report.externalTradedVolume = 1000;

    addExecution(report, 2000, 2000, 10000);

    const auto metrics =
        ExecutionMetrics::calculate(report);

    ASSERT_TRUE(
        metrics.realizedParticipationRate.has_value()
    );

    EXPECT_EQ(
        *metrics.realizedParticipationRate,
        2.0L
    );
}

TEST(ExecutionMetricsTest, CalculatesSellParticipation) {
    auto report = makeReport(Side::Sell, 1000);

    report.externalTradedVolume = 4000;

    addExecution(report, 1000, 1000, 10000);

    const auto metrics =
        ExecutionMetrics::calculate(report);

    ASSERT_TRUE(
        metrics.realizedParticipationRate.has_value()
    );

    EXPECT_NEAR(
        *metrics.realizedParticipationRate,
        0.25L,
        1e-12L
    );
}

TEST(ImplementationShortfallTest, CalculatesTerminalMidpoint) {
    auto report = makeReport(Side::Buy, 100);

    report.terminalBid = 10018;
    report.terminalAsk = 10022;

    const auto metrics =
        ExecutionMetrics::calculate(report);

    ASSERT_TRUE(metrics.terminalMidpoint.has_value());

    EXPECT_NEAR(
        *metrics.terminalMidpoint,
        100.20,
        1e-10
    );
}

TEST(ImplementationShortfallTest, SupportsHalfCentTerminalMidpoint) {
    auto report = makeReport(Side::Buy, 100);

    report.terminalBid = 10000;
    report.terminalAsk = 10001;

    const auto metrics =
        ExecutionMetrics::calculate(report);

    ASSERT_TRUE(metrics.terminalMidpoint.has_value());

    EXPECT_NEAR(
        *metrics.terminalMidpoint,
        100.005,
        1e-10
    );
}

TEST(ImplementationShortfallTest, MissingTerminalBidLeavesMidpointUnavailable) {
    auto report = makeReport(Side::Buy, 100);

    report.terminalAsk = 10002;

    const auto metrics =
        ExecutionMetrics::calculate(report);

    EXPECT_FALSE(metrics.terminalMidpoint.has_value());
}

TEST(ImplementationShortfallTest, MissingTerminalAskLeavesMidpointUnavailable) {
    auto report = makeReport(Side::Buy, 100);

    report.terminalBid = 9998;

    const auto metrics =
        ExecutionMetrics::calculate(report);

    EXPECT_FALSE(metrics.terminalMidpoint.has_value());
}

TEST(ImplementationShortfallTest, RejectsNonPositiveTerminalPrices) {
    auto report = makeReport(Side::Buy, 100);

    report.terminalBid = 0;
    report.terminalAsk = 10002;

    EXPECT_THROW(
        static_cast<void>(
            ExecutionMetrics::calculate(report)
        ),
        std::invalid_argument
    );

    report.terminalBid = 9998;
    report.terminalAsk = -1;

    EXPECT_THROW(
        static_cast<void>(
            ExecutionMetrics::calculate(report)
        ),
        std::invalid_argument
    );
}

TEST(ImplementationShortfallTest, RejectsLockedTerminalSpread) {
    auto report = makeReport(Side::Buy, 100);

    report.terminalBid = 10000;
    report.terminalAsk = 10000;

    EXPECT_THROW(
        static_cast<void>(
            ExecutionMetrics::calculate(report)
        ),
        std::invalid_argument
    );
}

TEST(ImplementationShortfallTest, RejectsCrossedTerminalSpread) {
    auto report = makeReport(Side::Sell, 100);

    report.terminalBid = 10005;
    report.terminalAsk = 10000;

    EXPECT_THROW(
        static_cast<void>(
            ExecutionMetrics::calculate(report)
        ),
        std::invalid_argument
    );
}

TEST(ImplementationShortfallTest, FullyExecutedBuyHasZeroOpportunityCost) {
    auto report = makeReport(Side::Buy, 1000);

    addExecution(report, 1000, 1000, 10005);

    report.terminalBid = 10198;
    report.terminalAsk = 10202;

    const auto metrics =
        ExecutionMetrics::calculate(report);

    ASSERT_TRUE(metrics.opportunityCostDollars.has_value());
    ASSERT_TRUE(metrics.opportunityCostBps.has_value());
    ASSERT_TRUE(metrics.implementationShortfallDollars.has_value());
    ASSERT_TRUE(metrics.implementationShortfallBps.has_value());

    EXPECT_NEAR(*metrics.opportunityCostDollars, 0.0, 1e-10);
    EXPECT_NEAR(*metrics.opportunityCostBps, 0.0, 1e-10);
    EXPECT_NEAR(*metrics.implementationShortfallDollars, 50.0, 1e-10);
    EXPECT_NEAR(*metrics.implementationShortfallBps, 5.0, 1e-10);
}

TEST(ImplementationShortfallTest, FullyExecutedSellHasZeroOpportunityCost) {
    auto report = makeReport(Side::Sell, 1000);

    addExecution(report, 1000, 1000, 9995);

    report.terminalBid = 9798;
    report.terminalAsk = 9802;

    const auto metrics =
        ExecutionMetrics::calculate(report);

    ASSERT_TRUE(metrics.opportunityCostDollars.has_value());
    ASSERT_TRUE(metrics.implementationShortfallDollars.has_value());
    ASSERT_TRUE(metrics.implementationShortfallBps.has_value());

    EXPECT_NEAR(*metrics.opportunityCostDollars, 0.0, 1e-10);
    EXPECT_NEAR(*metrics.implementationShortfallDollars, 50.0, 1e-10);
    EXPECT_NEAR(*metrics.implementationShortfallBps, 5.0, 1e-10);
}

TEST(ImplementationShortfallTest, FullFillDoesNotRequireTerminalQuotes) {
    auto report = makeReport(Side::Buy, 500);

    addExecution(report, 500, 500, 10010);

    const auto metrics =
        ExecutionMetrics::calculate(report);

    EXPECT_FALSE(metrics.terminalMidpoint.has_value());

    ASSERT_TRUE(metrics.executionCostDollars.has_value());
    ASSERT_TRUE(metrics.executionCostBps.has_value());
    ASSERT_TRUE(metrics.opportunityCostDollars.has_value());
    ASSERT_TRUE(metrics.implementationShortfallDollars.has_value());
    ASSERT_TRUE(metrics.implementationShortfallBps.has_value());

    EXPECT_NEAR(*metrics.opportunityCostDollars, 0.0, 1e-10);

    EXPECT_NEAR(
        *metrics.implementationShortfallDollars,
        *metrics.executionCostDollars,
        1e-10
    );

    EXPECT_NEAR(
        *metrics.implementationShortfallBps,
        *metrics.executionCostBps,
        1e-10
    );

    EXPECT_NEAR(*metrics.implementationShortfallDollars, 50.0, 1e-10);
    EXPECT_NEAR(*metrics.implementationShortfallBps, 10.0, 1e-10);
}

TEST(ImplementationShortfallTest, CalculatesPartialBuyShortfall) {
    auto report = makeReport(Side::Buy, 1000);

    addExecution(report, 1000, 600, 10005);

    report.terminalBid = 10018;
    report.terminalAsk = 10022;

    const auto metrics =
        ExecutionMetrics::calculate(report);

    EXPECT_EQ(metrics.executedQuantity, 600);
    EXPECT_EQ(metrics.unfilledQuantity, 400);

    ASSERT_TRUE(metrics.executionCostDollars.has_value());
    ASSERT_TRUE(metrics.opportunityCostDollars.has_value());
    ASSERT_TRUE(metrics.opportunityCostBps.has_value());
    ASSERT_TRUE(metrics.implementationShortfallDollars.has_value());
    ASSERT_TRUE(metrics.implementationShortfallBps.has_value());

    EXPECT_NEAR(*metrics.executionCostDollars, 30.0, 1e-10);
    EXPECT_NEAR(*metrics.opportunityCostDollars, 80.0, 1e-10);
    EXPECT_NEAR(*metrics.opportunityCostBps, 8.0, 1e-10);
    EXPECT_NEAR(*metrics.implementationShortfallDollars, 110.0, 1e-10);
    EXPECT_NEAR(*metrics.implementationShortfallBps, 11.0, 1e-10);
}

TEST(ImplementationShortfallTest, CalculatesPartialSellShortfall) {
    auto report = makeReport(Side::Sell, 1000);

    addExecution(report, 1000, 600, 9995);

    report.terminalBid = 9978;
    report.terminalAsk = 9982;

    const auto metrics =
        ExecutionMetrics::calculate(report);

    ASSERT_TRUE(metrics.executionCostDollars.has_value());
    ASSERT_TRUE(metrics.opportunityCostDollars.has_value());
    ASSERT_TRUE(metrics.opportunityCostBps.has_value());
    ASSERT_TRUE(metrics.implementationShortfallDollars.has_value());
    ASSERT_TRUE(metrics.implementationShortfallBps.has_value());

    EXPECT_NEAR(*metrics.executionCostDollars, 30.0, 1e-10);
    EXPECT_NEAR(*metrics.opportunityCostDollars, 80.0, 1e-10);
    EXPECT_NEAR(*metrics.opportunityCostBps, 8.0, 1e-10);
    EXPECT_NEAR(*metrics.implementationShortfallDollars, 110.0, 1e-10);
    EXPECT_NEAR(*metrics.implementationShortfallBps, 11.0, 1e-10);
}

TEST(ImplementationShortfallTest, RecognizesFavorableBuyOpportunityCost) {
    auto report = makeReport(Side::Buy, 1000);

    addExecution(report, 1000, 600, 10005);

    report.terminalBid = 9978;
    report.terminalAsk = 9982;

    const auto metrics =
        ExecutionMetrics::calculate(report);

    ASSERT_TRUE(metrics.opportunityCostDollars.has_value());
    ASSERT_TRUE(metrics.implementationShortfallDollars.has_value());
    ASSERT_TRUE(metrics.implementationShortfallBps.has_value());

    EXPECT_NEAR(*metrics.opportunityCostDollars, -80.0, 1e-10);
    EXPECT_NEAR(*metrics.implementationShortfallDollars, -50.0, 1e-10);
    EXPECT_NEAR(*metrics.implementationShortfallBps, -5.0, 1e-10);
}

TEST(ImplementationShortfallTest, RecognizesFavorableSellOpportunityCost) {
    auto report = makeReport(Side::Sell, 1000);

    addExecution(report, 1000, 600, 9995);

    report.terminalBid = 10018;
    report.terminalAsk = 10022;

    const auto metrics =
        ExecutionMetrics::calculate(report);

    ASSERT_TRUE(metrics.opportunityCostDollars.has_value());
    ASSERT_TRUE(metrics.implementationShortfallDollars.has_value());
    ASSERT_TRUE(metrics.implementationShortfallBps.has_value());

    EXPECT_NEAR(*metrics.opportunityCostDollars, -80.0, 1e-10);
    EXPECT_NEAR(*metrics.implementationShortfallDollars, -50.0, 1e-10);
    EXPECT_NEAR(*metrics.implementationShortfallBps, -5.0, 1e-10);
}

TEST(ImplementationShortfallTest, UnchangedMarketHasZeroOpportunityCost) {
    auto report = makeReport(Side::Buy, 1000);

    addExecution(report, 1000, 400, 10010);

    report.terminalBid = 9998;
    report.terminalAsk = 10002;

    const auto metrics =
        ExecutionMetrics::calculate(report);

    ASSERT_TRUE(metrics.opportunityCostDollars.has_value());
    ASSERT_TRUE(metrics.opportunityCostBps.has_value());
    ASSERT_TRUE(metrics.implementationShortfallDollars.has_value());
    ASSERT_TRUE(metrics.implementationShortfallBps.has_value());

    EXPECT_NEAR(*metrics.opportunityCostDollars, 0.0, 1e-10);
    EXPECT_NEAR(*metrics.opportunityCostBps, 0.0, 1e-10);
    EXPECT_NEAR(*metrics.implementationShortfallDollars, 40.0, 1e-10);
    EXPECT_NEAR(*metrics.implementationShortfallBps, 4.0, 1e-10);
}

TEST(ImplementationShortfallTest, CalculatesCompletelyUnfilledBuy) {
    auto report = makeReport(Side::Buy, 1000);

    report.terminalBid = 10098;
    report.terminalAsk = 10102;

    const auto metrics =
        ExecutionMetrics::calculate(report);

    EXPECT_EQ(metrics.executedQuantity, 0);
    EXPECT_EQ(metrics.unfilledQuantity, 1000);

    EXPECT_FALSE(metrics.averageExecutionPrice.has_value());
    EXPECT_FALSE(metrics.executionCostDollars.has_value());
    EXPECT_FALSE(metrics.executionCostBps.has_value());

    ASSERT_TRUE(metrics.opportunityCostDollars.has_value());
    ASSERT_TRUE(metrics.implementationShortfallDollars.has_value());
    ASSERT_TRUE(metrics.implementationShortfallBps.has_value());

    EXPECT_NEAR(*metrics.opportunityCostDollars, 1000.0, 1e-10);
    EXPECT_NEAR(*metrics.implementationShortfallDollars, 1000.0, 1e-10);
    EXPECT_NEAR(*metrics.implementationShortfallBps, 100.0, 1e-10);
}

TEST(ImplementationShortfallTest, CalculatesCompletelyUnfilledSell) {
    auto report = makeReport(Side::Sell, 1000);

    report.terminalBid = 9898;
    report.terminalAsk = 9902;

    const auto metrics =
        ExecutionMetrics::calculate(report);

    EXPECT_FALSE(metrics.executionCostDollars.has_value());

    ASSERT_TRUE(metrics.opportunityCostDollars.has_value());
    ASSERT_TRUE(metrics.implementationShortfallDollars.has_value());
    ASSERT_TRUE(metrics.implementationShortfallBps.has_value());

    EXPECT_NEAR(*metrics.opportunityCostDollars, 1000.0, 1e-10);
    EXPECT_NEAR(*metrics.implementationShortfallDollars, 1000.0, 1e-10);
    EXPECT_NEAR(*metrics.implementationShortfallBps, 100.0, 1e-10);
}

TEST(ImplementationShortfallTest, UnfilledOrderWithUnchangedMarketHasZeroShortfall) {
    auto report = makeReport(Side::Buy, 1000);

    report.terminalBid = 9998;
    report.terminalAsk = 10002;

    const auto metrics =
        ExecutionMetrics::calculate(report);

    ASSERT_TRUE(metrics.opportunityCostDollars.has_value());
    ASSERT_TRUE(metrics.opportunityCostBps.has_value());
    ASSERT_TRUE(metrics.implementationShortfallDollars.has_value());
    ASSERT_TRUE(metrics.implementationShortfallBps.has_value());

    EXPECT_NEAR(*metrics.opportunityCostDollars, 0.0, 1e-10);
    EXPECT_NEAR(*metrics.opportunityCostBps, 0.0, 1e-10);
    EXPECT_NEAR(*metrics.implementationShortfallDollars, 0.0, 1e-10);
    EXPECT_NEAR(*metrics.implementationShortfallBps, 0.0, 1e-10);
}

TEST(ImplementationShortfallTest, MissingArrivalBenchmarkPreventsShortfall) {
    auto report = makeReport(Side::Buy, 1000);

    addExecution(report, 1000, 600, 10005);

    report.arrivalBid.reset();

    report.terminalBid = 10018;
    report.terminalAsk = 10022;

    const auto metrics =
        ExecutionMetrics::calculate(report);

    EXPECT_FALSE(metrics.arrivalMidpoint.has_value());
    EXPECT_TRUE(metrics.terminalMidpoint.has_value());

    EXPECT_FALSE(metrics.opportunityCostDollars.has_value());
    EXPECT_FALSE(metrics.opportunityCostBps.has_value());
    EXPECT_FALSE(metrics.implementationShortfallDollars.has_value());
    EXPECT_FALSE(metrics.implementationShortfallBps.has_value());
}

TEST(ImplementationShortfallTest, MissingTerminalBenchmarkPreventsPartialShortfall) {
    auto report = makeReport(Side::Buy, 1000);

    addExecution(report, 1000, 600, 10005);

    const auto metrics =
        ExecutionMetrics::calculate(report);

    EXPECT_TRUE(metrics.executionCostDollars.has_value());
    EXPECT_FALSE(metrics.terminalMidpoint.has_value());

    EXPECT_FALSE(metrics.opportunityCostDollars.has_value());
    EXPECT_FALSE(metrics.opportunityCostBps.has_value());
    EXPECT_FALSE(metrics.implementationShortfallDollars.has_value());
    EXPECT_FALSE(metrics.implementationShortfallBps.has_value());
}

TEST(ImplementationShortfallTest, MissingTerminalBenchmarkPreventsUnfilledShortfall) {
    const auto report = makeReport(Side::Sell, 1000);

    const auto metrics =
        ExecutionMetrics::calculate(report);

    EXPECT_FALSE(metrics.terminalMidpoint.has_value());
    EXPECT_FALSE(metrics.opportunityCostDollars.has_value());
    EXPECT_FALSE(metrics.opportunityCostBps.has_value());
    EXPECT_FALSE(metrics.implementationShortfallDollars.has_value());
    EXPECT_FALSE(metrics.implementationShortfallBps.has_value());
}

TEST(ImplementationShortfallTest, MissingArrivalBenchmarkPreventsFullFillShortfall) {
    auto report = makeReport(Side::Sell, 1000);

    addExecution(report, 1000, 1000, 9995);

    report.arrivalAsk.reset();

    const auto metrics =
        ExecutionMetrics::calculate(report);

    ASSERT_TRUE(metrics.opportunityCostDollars.has_value());

    EXPECT_NEAR(*metrics.opportunityCostDollars, 0.0, 1e-10);

    EXPECT_FALSE(metrics.opportunityCostBps.has_value());
    EXPECT_FALSE(metrics.implementationShortfallDollars.has_value());
    EXPECT_FALSE(metrics.implementationShortfallBps.has_value());
}

TEST(ImplementationShortfallTest, NormalizesUsingRequestedParentNotional) {
    auto report = makeReport(Side::Buy, 1000);

    addExecution(report, 1000, 250, 10010);

    report.terminalBid = 10018;
    report.terminalAsk = 10022;

    const auto metrics =
        ExecutionMetrics::calculate(report);

    ASSERT_TRUE(metrics.executionCostDollars.has_value());
    ASSERT_TRUE(metrics.executionCostBps.has_value());
    ASSERT_TRUE(metrics.opportunityCostDollars.has_value());
    ASSERT_TRUE(metrics.opportunityCostBps.has_value());
    ASSERT_TRUE(metrics.implementationShortfallDollars.has_value());
    ASSERT_TRUE(metrics.implementationShortfallBps.has_value());

    EXPECT_NEAR(*metrics.executionCostDollars, 25.0, 1e-10);
    EXPECT_NEAR(*metrics.executionCostBps, 10.0, 1e-10);

    EXPECT_NEAR(*metrics.opportunityCostDollars, 150.0, 1e-10);
    EXPECT_NEAR(*metrics.opportunityCostBps, 15.0, 1e-10);

    EXPECT_NEAR(*metrics.implementationShortfallDollars, 175.0, 1e-10);
    EXPECT_NEAR(*metrics.implementationShortfallBps, 17.5, 1e-10);

    EXPECT_NEAR(
        *metrics.implementationShortfallBps,
        *metrics.executionCostBps * metrics.fillRate +
            *metrics.opportunityCostBps,
        1e-10
    );
}

TEST(ImplementationShortfallTest, PreservesHalfCentOpportunityCost) {
    auto report = makeReport(Side::Buy, 1000);

    addExecution(report, 1000, 500, 10000);

    report.terminalBid = 10000;
    report.terminalAsk = 10001;

    const auto metrics =
        ExecutionMetrics::calculate(report);

    ASSERT_TRUE(metrics.terminalMidpoint.has_value());
    ASSERT_TRUE(metrics.executionCostDollars.has_value());
    ASSERT_TRUE(metrics.opportunityCostDollars.has_value());
    ASSERT_TRUE(metrics.implementationShortfallDollars.has_value());
    ASSERT_TRUE(metrics.implementationShortfallBps.has_value());

    EXPECT_NEAR(*metrics.terminalMidpoint, 100.005, 1e-10);
    EXPECT_NEAR(*metrics.executionCostDollars, 0.0, 1e-10);
    EXPECT_NEAR(*metrics.opportunityCostDollars, 2.5, 1e-10);
    EXPECT_NEAR(*metrics.implementationShortfallDollars, 2.5, 1e-10);
    EXPECT_NEAR(*metrics.implementationShortfallBps, 0.25, 1e-10);
}

} // namespace
} // namespace riskbook