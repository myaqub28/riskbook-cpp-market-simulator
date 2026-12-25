#include "riskbook/PovExecutor.hpp"
#include "riskbook/ExecutionMetrics.hpp"
#include "riskbook/SimulationConfig.hpp"

#include <gtest/gtest.h>

#include <limits>
#include <optional>
#include <stdexcept>

namespace riskbook {
namespace {
TEST(PovExecutorTest, StoresValidConfiguration) {
    const PovExecutor executor{
        PovStrategy{1000},
        120.0,
        12
    };

    EXPECT_DOUBLE_EQ(executor.durationSeconds(), 120.0);
    EXPECT_EQ(executor.observationCount(), 12u);
    EXPECT_DOUBLE_EQ(executor.intervalSeconds(), 10.0);
}

TEST(PovExecutorTest, CalculatesFractionalObservationInterval) {
    const PovExecutor executor{
        PovStrategy{1500},
        15.0,
        12
    };

    EXPECT_DOUBLE_EQ(executor.intervalSeconds(), 1.25);
}

TEST(PovExecutorTest, RejectsZeroDuration) {
    EXPECT_THROW(
        (PovExecutor{PovStrategy{1000}, 0.0, 12}),
        std::invalid_argument
    );
}

TEST(PovExecutorTest, RejectsNegativeDuration) {
    EXPECT_THROW(
        (PovExecutor{PovStrategy{1000}, -10.0, 12}),
        std::invalid_argument
    );
}

TEST(PovExecutorTest, RejectsInfiniteDuration) {
    const double infinity =
        std::numeric_limits<double>::infinity();

    EXPECT_THROW(
        (PovExecutor{PovStrategy{1000}, infinity, 12}),
        std::invalid_argument
    );
}

TEST(PovExecutorTest, RejectsNaNDuration) {
    const double nan =
        std::numeric_limits<double>::quiet_NaN();

    EXPECT_THROW(
        (PovExecutor{PovStrategy{1000}, nan, 12}),
        std::invalid_argument
    );
}

TEST(PovExecutorTest, RejectsZeroObservationCount) {
    EXPECT_THROW(
        (PovExecutor{PovStrategy{1000}, 120.0, 0}),
        std::invalid_argument
    );
}

TEST(PovExecutorTest, RejectsInvalidParentOrder) {
    MarketSimulator simulator{SimulationConfig{}};

    const PovExecutor executor{
        PovStrategy{1000},
        120.0,
        12
    };

    const ParentOrder parent{0, Side::Buy, 1000};

    EXPECT_THROW(
        static_cast<void>(
            executor.execute(simulator, parent)
        ),
        std::invalid_argument
    );

    EXPECT_DOUBLE_EQ(simulator.currentTime(), 0.0);
}

TEST(PovExecutorTest, RejectsNegativeWarmup) {
    MarketSimulator simulator{SimulationConfig{}};

    const PovExecutor executor{
        PovStrategy{1000},
        120.0,
        12
    };

    const ParentOrder parent{1, Side::Buy, 1000};

    EXPECT_THROW(
        static_cast<void>(
            executor.execute(simulator, parent, -1.0)
        ),
        std::invalid_argument
    );

    EXPECT_DOUBLE_EQ(simulator.currentTime(), 0.0);
}

TEST(PovExecutorTest, RejectsInfiniteWarmup) {
    MarketSimulator simulator{SimulationConfig{}};

    const PovExecutor executor{
        PovStrategy{1000},
        120.0,
        12
    };

    const ParentOrder parent{1, Side::Buy, 1000};

    const double infinity =
        std::numeric_limits<double>::infinity();

    EXPECT_THROW(
        static_cast<void>(
            executor.execute(simulator, parent, infinity)
        ),
        std::invalid_argument
    );
}

TEST(PovExecutorTest, AdvancesThroughExecutionWindow) {
    MarketSimulator simulator{SimulationConfig{}};

    const PovExecutor executor{
        PovStrategy{1000},
        20.0,
        4
    };

    const ParentOrder parent{1, Side::Buy, 1000};

    const auto report =
        executor.execute(simulator, parent, 10.0);

    EXPECT_DOUBLE_EQ(report.startTime, 10.0);
    EXPECT_DOUBLE_EQ(report.endTime, 30.0);
    EXPECT_DOUBLE_EQ(simulator.currentTime(), 30.0);

    EXPECT_EQ(report.parent, parent);

    EXPECT_EQ(
        report.submissionPolicy,
        SubmissionPolicy::RetryUnfilled
    );
}

TEST(PovExecutorTest, RespectsExistingSimulationTime) {
    MarketSimulator simulator{SimulationConfig{}};

    simulator.advanceTo(15.0);

    const PovExecutor executor{
        PovStrategy{1000},
        20.0,
        4
    };

    const ParentOrder parent{1, Side::Sell, 1000};

    const auto report =
        executor.execute(simulator, parent, 5.0);

    EXPECT_DOUBLE_EQ(report.startTime, 20.0);
    EXPECT_DOUBLE_EQ(report.endTime, 40.0);
    EXPECT_DOUBLE_EQ(simulator.currentTime(), 40.0);
}

TEST(PovExecutorTest, SkipsOrdersWithoutExternalVolume) {
    SimulationConfig config{};

    config.buyProbability = 1.0;
    config.marketOrderProbability = 0.0;
    config.cancellationProbability = 0.0;

    MarketSimulator simulator{config};

    const PovExecutor executor{
        PovStrategy{1000},
        20.0,
        4
    };

    const ParentOrder parent{1, Side::Buy, 1000};

    const auto report =
        executor.execute(simulator, parent, 5.0);

    EXPECT_TRUE(report.executions.empty());
    EXPECT_EQ(simulator.stats().tradedVolume, 0);

    EXPECT_DOUBLE_EQ(simulator.currentTime(), 25.0);

    const auto metrics =
        ExecutionMetrics::calculate(report);

    EXPECT_EQ(metrics.executedQuantity, 0);
    EXPECT_EQ(metrics.unfilledQuantity, 1000);
    EXPECT_DOUBLE_EQ(metrics.fillRate, 0.0);
}

TEST(PovExecutorTest, ExcludesWarmupTradingVolume) {
    const SimulationConfig config{};

    MarketSimulator reference{config};
    MarketSimulator simulator{config};

    const PovStrategy strategy{1000};

    const PovExecutor executor{
        strategy,
        10.0,
        1
    };

    const ParentOrder parent{1, Side::Buy, 1000000};

    reference.advanceTo(60.0);

    const Quantity warmupVolume =
        reference.stats().tradedVolume;

    ASSERT_GT(warmupVolume, 0);

    const auto expectedBid =
        reference.orderBook().bestBid();

    const auto expectedAsk =
        reference.orderBook().bestAsk();

    reference.advanceTo(70.0);

    const Quantity externalVolume =
        reference.stats().tradedVolume - warmupVolume;

    const Quantity expectedTarget =
        strategy.targetQuantity(externalVolume);

    ASSERT_GT(expectedTarget, 0);
    ASSERT_LE(expectedTarget, parent.quantity);

    const auto report =
        executor.execute(simulator, parent, 60.0);

    EXPECT_EQ(report.arrivalBid, expectedBid);
    EXPECT_EQ(report.arrivalAsk, expectedAsk);

    ASSERT_EQ(report.executions.size(), 1u);

    EXPECT_EQ(
        report.executions.front().requestedQuantity(),
        expectedTarget
    );

    EXPECT_EQ(
        simulator.stats().tradedVolume,
        reference.stats().tradedVolume
    );
}

TEST(PovExecutorTest, RespectsObservationSchedule) {
    MarketSimulator simulator{SimulationConfig{}};

    const PovExecutor executor{
        PovStrategy{1000},
        40.0,
        8
    };

    const ParentOrder parent{1, Side::Buy, 1000000};

    const auto report =
        executor.execute(simulator, parent, 10.0);

    ASSERT_FALSE(report.executions.empty());

    EXPECT_LE(report.executions.size(), 8u);

    double previousTime = report.startTime;

    for (const auto& execution : report.executions) {
        const auto& child = execution.scheduledOrder;

        EXPECT_GT(execution.submissionTime, previousTime);

        EXPECT_LE(
            execution.submissionTime,
            report.endTime
        );

        EXPECT_DOUBLE_EQ(
            child.scheduledTime,
            static_cast<double>(child.sliceIndex + 1) * 5.0
        );

        EXPECT_DOUBLE_EQ(
            execution.submissionTime,
            report.startTime + child.scheduledTime
        );

        EXPECT_EQ(child.parentId, parent.id);
        EXPECT_EQ(child.side, parent.side);
        EXPECT_GT(child.quantity, 0);

        previousTime = execution.submissionTime;
    }
}

TEST(PovExecutorTest, NeverExceedsParentQuantity) {
    MarketSimulator simulator{SimulationConfig{}};

    const PovExecutor executor{
        PovStrategy{10000},
        60.0,
        12
    };

    const ParentOrder parent{1, Side::Buy, 100};

    const auto report =
        executor.execute(simulator, parent, 60.0);

    ASSERT_FALSE(report.executions.empty());

    Quantity executed{};

    for (const auto& execution : report.executions) {
        EXPECT_LE(
            execution.requestedQuantity(),
            parent.quantity - executed
        );

        executed += execution.executedQuantity();

        EXPECT_LE(executed, parent.quantity);
    }

    const auto metrics =
        ExecutionMetrics::calculate(report);

    EXPECT_EQ(metrics.executedQuantity, executed);
    EXPECT_LE(metrics.fillRate, 1.0);
}

TEST(PovExecutorTest, ReproducesSeededExecution) {
    const SimulationConfig config{};

    MarketSimulator first{config};
    MarketSimulator second{config};

    const PovExecutor executor{
        PovStrategy{1500},
        30.0,
        6
    };

    const ParentOrder parent{1, Side::Sell, 10000};

    const auto firstReport =
        executor.execute(first, parent, 10.0);

    const auto secondReport =
        executor.execute(second, parent, 10.0);

    EXPECT_EQ(firstReport.arrivalBid, secondReport.arrivalBid);
    EXPECT_EQ(firstReport.arrivalAsk, secondReport.arrivalAsk);

    ASSERT_FALSE(firstReport.executions.empty());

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

TEST(PovExecutorTest, SupportsPartialFillRetryAccounting) {
    ExecutionReport report{};

    report.parent = ParentOrder{1, Side::Buy, 1000};

    report.startTime = 0.0;
    report.endTime = 20.0;

    report.arrivalBid = 9999;
    report.arrivalAsk = 10001;

    report.submissionPolicy =
        SubmissionPolicy::RetryUnfilled;

    ExecutionResult first{
        Order{100, Side::Buy, 500, std::nullopt}
    };

    first.recordTrade(
        Trade{10, 100, 10002, 300, Side::Buy}
    );

    ExecutionResult second{
        Order{101, Side::Buy, 700, std::nullopt}
    };

    second.recordTrade(
        Trade{11, 101, 10003, 700, Side::Buy}
    );

    report.executions.push_back(
        StrategyExecution{
            ScheduledOrder{1, 0, Side::Buy, 500, 10.0},
            10.0,
            first
        }
    );

    report.executions.push_back(
        StrategyExecution{
            ScheduledOrder{1, 1, Side::Buy, 700, 20.0},
            20.0,
            second
        }
    );

    const auto metrics =
        ExecutionMetrics::calculate(report);

    EXPECT_EQ(metrics.requestedQuantity, 1000);
    EXPECT_EQ(metrics.executedQuantity, 1000);
    EXPECT_EQ(metrics.unfilledQuantity, 0);
    EXPECT_EQ(metrics.childOrderCount, 2u);
    EXPECT_EQ(metrics.tradeCount, 2u);
    EXPECT_DOUBLE_EQ(metrics.fillRate, 1.0);

    ASSERT_TRUE(metrics.executionCostDollars.has_value());

    EXPECT_NEAR(
        *metrics.executionCostDollars,
        27.0L,
        1e-9L
    );

    report.submissionPolicy =
        SubmissionPolicy::FixedSchedule;

    EXPECT_THROW(
        static_cast<void>(
            ExecutionMetrics::calculate(report)
        ),
        std::invalid_argument
    );
}

} // namespace
} // namespace riskbook