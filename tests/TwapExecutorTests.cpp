#include "riskbook/TwapExecutor.hpp"

#include <gtest/gtest.h>

#include <limits>
#include <stdexcept>

namespace riskbook {
namespace {

SimulationConfig createSellLiquidityConfig() {
    SimulationConfig config;

    config.buyProbability = 0.0;
    config.marketOrderProbability = 0.0;
    config.cancellationProbability = 0.0;

    config.minQuantity = 100;
    config.maxQuantity = 100;
    config.maxPriceOffset = 0;

    return config;
}

TEST(TwapExecutorTest, RejectsNegativeWarmup) {
    const SimulationConfig config;
    MarketSimulator simulator{config};

    const TwapStrategy strategy{60.0, 5};
    const TwapExecutor executor{strategy};

    const ParentOrder parent{1, Side::Buy, 100};

    EXPECT_THROW(
        static_cast<void>(
            executor.execute(simulator, parent, -1.0)
        ),
        std::invalid_argument
    );

    EXPECT_EQ(simulator.eventCount(), 0u);
}

TEST(TwapExecutorTest, RejectsInfiniteWarmup) {
    const SimulationConfig config;
    MarketSimulator simulator{config};

    const TwapStrategy strategy{60.0, 5};
    const TwapExecutor executor{strategy};

    const ParentOrder parent{1, Side::Buy, 100};

    EXPECT_THROW(
        static_cast<void>(
            executor.execute(
                simulator,
                parent,
                std::numeric_limits<double>::infinity()
            )
        ),
        std::invalid_argument
    );
}

TEST(TwapExecutorTest, RejectsNaNWarmup) {
    const SimulationConfig config;
    MarketSimulator simulator{config};

    const TwapStrategy strategy{60.0, 5};
    const TwapExecutor executor{strategy};

    const ParentOrder parent{1, Side::Buy, 100};

    EXPECT_THROW(
        static_cast<void>(
            executor.execute(
                simulator,
                parent,
                std::numeric_limits<double>::quiet_NaN()
            )
        ),
        std::invalid_argument
    );
}

TEST(TwapExecutorTest, InvalidParentPreservesMarketState) {
    const SimulationConfig config;
    MarketSimulator simulator{config};

    const TwapStrategy strategy{60.0, 5};
    const TwapExecutor executor{strategy};

    const ParentOrder parent{0, Side::Buy, 100};

    EXPECT_THROW(
        static_cast<void>(
            executor.execute(simulator, parent, 10.0)
        ),
        std::invalid_argument
    );

    EXPECT_EQ(simulator.eventCount(), 0u);
    EXPECT_DOUBLE_EQ(simulator.currentTime(), 0.0);
}

TEST(TwapExecutorTest, RecordsParentOrder) {
    const SimulationConfig config;
    MarketSimulator simulator{config};

    const TwapStrategy strategy{60.0, 5};
    const TwapExecutor executor{strategy};

    const ParentOrder parent{123, Side::Buy, 100};

    const auto report =
        executor.execute(simulator, parent, 10.0);

    EXPECT_EQ(report.parent, parent);
}

TEST(TwapExecutorTest, RecordsExecutionWindow) {
    const SimulationConfig config;
    MarketSimulator simulator{config};

    const TwapStrategy strategy{120.0, 6};
    const TwapExecutor executor{strategy};

    const ParentOrder parent{1, Side::Buy, 1000};

    const auto report =
        executor.execute(simulator, parent, 60.0);

    EXPECT_DOUBLE_EQ(report.startTime, 60.0);
    EXPECT_DOUBLE_EQ(report.endTime, 180.0);
    EXPECT_DOUBLE_EQ(simulator.currentTime(), 180.0);
}

TEST(TwapExecutorTest, SubmitsRequestedNumberOfChildren) {
    const SimulationConfig config;
    MarketSimulator simulator{config};

    const TwapStrategy strategy{60.0, 10};
    const TwapExecutor executor{strategy};

    const ParentOrder parent{1, Side::Buy, 1000};

    const auto report =
        executor.execute(simulator, parent, 10.0);

    EXPECT_EQ(report.executions.size(), 10u);
}

TEST(TwapExecutorTest, SubmitsAtCorrectAbsoluteTimes) {
    const SimulationConfig config;
    MarketSimulator simulator{config};

    const TwapStrategy strategy{120.0, 6};
    const TwapExecutor executor{strategy};

    const ParentOrder parent{1, Side::Buy, 10000};

    const auto report =
        executor.execute(simulator, parent, 60.0);

    ASSERT_EQ(report.executions.size(), 6u);

    EXPECT_DOUBLE_EQ(report.executions[0].submissionTime, 60.0);
    EXPECT_DOUBLE_EQ(report.executions[1].submissionTime, 80.0);
    EXPECT_DOUBLE_EQ(report.executions[2].submissionTime, 100.0);
    EXPECT_DOUBLE_EQ(report.executions[3].submissionTime, 120.0);
    EXPECT_DOUBLE_EQ(report.executions[4].submissionTime, 140.0);
    EXPECT_DOUBLE_EQ(report.executions[5].submissionTime, 160.0);
}

TEST(TwapExecutorTest, PreservesRequestedParentQuantity) {
    const SimulationConfig config;
    MarketSimulator simulator{config};

    const TwapStrategy strategy{60.0, 7};
    const TwapExecutor executor{strategy};

    const ParentOrder parent{1, Side::Buy, 10003};

    const auto report =
        executor.execute(simulator, parent, 10.0);

    Quantity total{};

    for (const auto& execution : report.executions) {
        total += execution.requestedQuantity();
    }

    EXPECT_EQ(total, parent.quantity);
}

TEST(TwapExecutorTest, ExecutesAgainstAvailableSellLiquidity) {
    const auto config = createSellLiquidityConfig();

    MarketSimulator simulator{config};

    simulator.run(10);

    const TwapStrategy strategy{10.0, 5};
    const TwapExecutor executor{strategy};

    const ParentOrder parent{1, Side::Buy, 500};

    const auto report =
        executor.execute(simulator, parent, 0.0);

    ASSERT_EQ(report.executions.size(), 5u);

    for (const auto& execution : report.executions) {
        EXPECT_TRUE(execution.fullyFilled());
        EXPECT_EQ(execution.executedQuantity(), 100);

        for (const auto& trade : execution.result.trades()) {
            EXPECT_EQ(trade.price, 10000);
        }
    }
}

TEST(TwapExecutorTest, CapturesArrivalPricesBeforeSubmission) {
    const auto config = createSellLiquidityConfig();

    MarketSimulator simulator{config};

    simulator.run(1);

    const TwapStrategy strategy{10.0, 1};
    const TwapExecutor executor{strategy};

    const ParentOrder parent{1, Side::Buy, 100};

    const auto report =
        executor.execute(simulator, parent, 0.0);

    EXPECT_FALSE(report.arrivalBid.has_value());

    ASSERT_TRUE(report.arrivalAsk.has_value());

    EXPECT_EQ(*report.arrivalAsk, 10000);

    ASSERT_EQ(report.executions.size(), 1u);
    EXPECT_TRUE(report.executions[0].fullyFilled());
}

TEST(TwapExecutorTest, HandlesInsufficientLiquidity) {
    SimulationConfig config;

    config.marketOrderProbability = 1.0;
    config.cancellationProbability = 0.0;

    MarketSimulator simulator{config};

    const TwapStrategy strategy{10.0, 5};
    const TwapExecutor executor{strategy};

    const ParentOrder parent{1, Side::Buy, 500};

    const auto report =
        executor.execute(simulator, parent, 10.0);

    ASSERT_EQ(report.executions.size(), 5u);

    for (const auto& execution : report.executions) {
        EXPECT_EQ(execution.executedQuantity(), 0);
        EXPECT_EQ(execution.unfilledQuantity(), 100);
        EXPECT_DOUBLE_EQ(execution.fillRate(), 0.0);
    }
}

TEST(TwapExecutorTest, PreservesBackgroundEventStream) {
    const SimulationConfig config;

    MarketSimulator first{config};
    MarketSimulator second{config};

    const TwapStrategy strategy{60.0, 6};
    const TwapExecutor executor{strategy};

    const ParentOrder parent{1, Side::Buy, 600};

    const auto report =
        executor.execute(first, parent, 10.0);

    second.advanceTo(70.0);

    EXPECT_EQ(first.eventCount(), second.eventCount());

    EXPECT_EQ(
        first.peekNextEvent(),
        second.peekNextEvent()
    );

    EXPECT_EQ(report.executions.size(), 6u);
}

TEST(TwapExecutorTest, ReproducesExecutionResults) {
    const SimulationConfig config;

    MarketSimulator first{config};
    MarketSimulator second{config};

    const TwapStrategy strategy{60.0, 6};
    const TwapExecutor executor{strategy};

    const ParentOrder parent{1, Side::Buy, 600};

    const auto firstReport =
        executor.execute(first, parent, 10.0);

    const auto secondReport =
        executor.execute(second, parent, 10.0);

    ASSERT_EQ(
        firstReport.executions.size(),
        secondReport.executions.size()
    );

    for (std::size_t i = 0;
         i < firstReport.executions.size();
         ++i) {
        const auto& a = firstReport.executions[i];
        const auto& b = secondReport.executions[i];

        EXPECT_EQ(a.scheduledOrder, b.scheduledOrder);

        EXPECT_DOUBLE_EQ(
            a.submissionTime,
            b.submissionTime
        );

        EXPECT_EQ(
            a.executedQuantity(),
            b.executedQuantity()
        );

        EXPECT_EQ(
            a.result.trades(),
            b.result.trades()
        );
    }
}

} // namespace
} // namespace riskbook