#include "riskbook/MarketSimulator.hpp"

#include <gtest/gtest.h>

#include <stdexcept>

namespace riskbook {
namespace {

TEST(MarketSimulatorTest, StartsEmpty) {
    const SimulationConfig config;
    const MarketSimulator simulator{config};

    EXPECT_EQ(simulator.eventCount(), 0u);
    EXPECT_DOUBLE_EQ(simulator.currentTime(), 0.0);
    EXPECT_EQ(simulator.activeOrderCount(), 0u);
    EXPECT_EQ(simulator.orderBook().activeOrderCount(), 0u);

    EXPECT_FALSE(simulator.orderBook().bestBid().has_value());
    EXPECT_FALSE(simulator.orderBook().bestAsk().has_value());
}

TEST(MarketSimulatorTest, RejectsInvalidConfiguration) {
    SimulationConfig config;

    config.arrivalRate = 0.0;

    EXPECT_THROW(
        (MarketSimulator{config}),
        std::invalid_argument
    );
}

TEST(MarketSimulatorTest, ProcessesSingleEvent) {
    const SimulationConfig config;
    MarketSimulator simulator{config};

    const auto event = simulator.step();

    EXPECT_EQ(event.sequence, 1u);
    EXPECT_EQ(simulator.eventCount(), 1u);

    EXPECT_DOUBLE_EQ(
        simulator.currentTime(),
        event.timestamp
    );
}

TEST(MarketSimulatorTest, ProcessesRequestedEventCount) {
    const SimulationConfig config;
    MarketSimulator simulator{config};

    simulator.run(1000);

    EXPECT_EQ(simulator.eventCount(), 1000u);
    EXPECT_GT(simulator.currentTime(), 0.0);
}

TEST(MarketSimulatorTest, ZeroEventsLeaveStateUnchanged) {
    const SimulationConfig config;
    MarketSimulator simulator{config};

    simulator.run(0);

    EXPECT_EQ(simulator.eventCount(), 0u);
    EXPECT_DOUBLE_EQ(simulator.currentTime(), 0.0);
    EXPECT_EQ(simulator.activeOrderCount(), 0u);
}

TEST(MarketSimulatorTest, BuyLimitOrdersAccumulate) {
    SimulationConfig config;

    config.buyProbability = 1.0;
    config.marketOrderProbability = 0.0;
    config.cancellationProbability = 0.0;

    MarketSimulator simulator{config};

    simulator.run(100);

    EXPECT_EQ(simulator.activeOrderCount(), 100u);

    EXPECT_EQ(
        simulator.orderBook().activeOrderCount(),
        100u
    );

    EXPECT_TRUE(simulator.orderBook().bestBid().has_value());
    EXPECT_FALSE(simulator.orderBook().bestAsk().has_value());

    for (OrderId id = 1; id <= 100; ++id) {
        EXPECT_TRUE(simulator.orderBook().hasOrder(id));
    }
}

TEST(MarketSimulatorTest, MarketOrdersNeverRest) {
    SimulationConfig config;

    config.marketOrderProbability = 1.0;
    config.cancellationProbability = 0.0;

    MarketSimulator simulator{config};

    simulator.run(1000);

    EXPECT_EQ(simulator.eventCount(), 1000u);
    EXPECT_EQ(simulator.activeOrderCount(), 0u);

    EXPECT_EQ(
        simulator.orderBook().activeOrderCount(),
        0u
    );

    EXPECT_FALSE(simulator.orderBook().bestBid().has_value());
    EXPECT_FALSE(simulator.orderBook().bestAsk().has_value());
}

TEST(MarketSimulatorTest, HandlesEmptyBookCancellations) {
    SimulationConfig config;

    config.marketOrderProbability = 0.0;
    config.cancellationProbability = 1.0;

    MarketSimulator simulator{config};

    EXPECT_NO_THROW(simulator.run(1000));

    EXPECT_EQ(simulator.eventCount(), 1000u);
    EXPECT_EQ(simulator.activeOrderCount(), 0u);

    EXPECT_EQ(
        simulator.orderBook().activeOrderCount(),
        0u
    );
}

TEST(MarketSimulatorTest, MaintainsActiveOrderConsistency) {
    const SimulationConfig config;
    MarketSimulator simulator{config};

    for (int i = 0; i < 10000; ++i) {
        const auto event = simulator.step();

        ASSERT_EQ(
            simulator.activeOrderCount(),
            simulator.orderBook().activeOrderCount()
        ) << "Mismatch at event " << event.sequence;

        const auto bid = simulator.orderBook().bestBid();
        const auto ask = simulator.orderBook().bestAsk();

        if (bid.has_value() && ask.has_value()) {
            ASSERT_LT(*bid, *ask)
                << "Crossed book at event " << event.sequence;
        }
    }
}

TEST(MarketSimulatorTest, SameSeedReproducesSimulation) {
    SimulationConfig config;

    config.seed = 123456;

    MarketSimulator first{config};
    MarketSimulator second{config};

    for (int i = 0; i < 5000; ++i) {
        const auto firstEvent = first.step();
        const auto secondEvent = second.step();

        ASSERT_EQ(firstEvent, secondEvent);

        ASSERT_EQ(
            first.activeOrderCount(),
            second.activeOrderCount()
        );

        ASSERT_EQ(
            first.orderBook().bestBid(),
            second.orderBook().bestBid()
        );

        ASSERT_EQ(
            first.orderBook().bestAsk(),
            second.orderBook().bestAsk()
        );
    }

    EXPECT_EQ(first.eventCount(), second.eventCount());

    EXPECT_DOUBLE_EQ(
        first.currentTime(),
        second.currentTime()
    );

    for (OrderId id = 1; id <= 5000; ++id) {
        EXPECT_EQ(
            first.orderBook().hasOrder(id),
            second.orderBook().hasOrder(id)
        );
    }
}

TEST(MarketSimulatorTest, StatisticsStartAtZero) {
    const SimulationConfig config;
    const MarketSimulator simulator{config};

    const auto& stats = simulator.stats();

    EXPECT_EQ(stats.limitOrders, 0u);
    EXPECT_EQ(stats.marketOrders, 0u);
    EXPECT_EQ(stats.cancellationAttempts, 0u);
    EXPECT_EQ(stats.successfulCancellations, 0u);
    EXPECT_EQ(stats.unsuccessfulCancellations, 0u);
    EXPECT_EQ(stats.trades, 0u);
    EXPECT_EQ(stats.submittedVolume, 0);
    EXPECT_EQ(stats.tradedVolume, 0);
    EXPECT_EQ(stats.unfilledMarketVolume, 0);
    EXPECT_EQ(stats.totalOrders(), 0u);
    EXPECT_EQ(stats.totalEvents(), 0u);
}

TEST(MarketSimulatorTest, CountsLimitOrders) {
    SimulationConfig config;

    config.marketOrderProbability = 0.0;
    config.cancellationProbability = 0.0;

    MarketSimulator simulator{config};

    simulator.run(1000);

    const auto& stats = simulator.stats();

    EXPECT_EQ(stats.limitOrders, 1000u);
    EXPECT_EQ(stats.marketOrders, 0u);
    EXPECT_EQ(stats.cancellationAttempts, 0u);
    EXPECT_EQ(stats.totalOrders(), 1000u);
}

TEST(MarketSimulatorTest, CountsMarketOrders) {
    SimulationConfig config;

    config.marketOrderProbability = 1.0;
    config.cancellationProbability = 0.0;

    MarketSimulator simulator{config};

    simulator.run(1000);

    const auto& stats = simulator.stats();

    EXPECT_EQ(stats.marketOrders, 1000u);
    EXPECT_EQ(stats.limitOrders, 0u);
    EXPECT_EQ(stats.trades, 0u);
    EXPECT_EQ(stats.tradedVolume, 0);
}

TEST(MarketSimulatorTest, CountsEmptyBookCancellations) {
    SimulationConfig config;

    config.marketOrderProbability = 0.0;
    config.cancellationProbability = 1.0;

    MarketSimulator simulator{config};

    simulator.run(500);

    const auto& stats = simulator.stats();

    EXPECT_EQ(stats.cancellationAttempts, 500u);
    EXPECT_EQ(stats.successfulCancellations, 0u);
    EXPECT_EQ(stats.unsuccessfulCancellations, 500u);
    EXPECT_EQ(stats.totalEvents(), 500u);
}

TEST(MarketSimulatorTest, TracksSubmittedVolume) {
    SimulationConfig config;

    config.minQuantity = 50;
    config.maxQuantity = 50;
    config.buyProbability = 1.0;
    config.marketOrderProbability = 0.0;
    config.cancellationProbability = 0.0;

    MarketSimulator simulator{config};

    simulator.run(100);

    const auto& stats = simulator.stats();

    EXPECT_EQ(stats.submittedVolume, 5000);
    EXPECT_EQ(stats.tradedVolume, 0);
    EXPECT_EQ(stats.trades, 0u);
}

TEST(MarketSimulatorTest, TracksUnfilledMarketVolume) {
    SimulationConfig config;

    config.minQuantity = 25;
    config.maxQuantity = 25;
    config.marketOrderProbability = 1.0;
    config.cancellationProbability = 0.0;

    MarketSimulator simulator{config};

    simulator.run(100);

    const auto& stats = simulator.stats();

    EXPECT_EQ(stats.submittedVolume, 2500);
    EXPECT_EQ(stats.unfilledMarketVolume, 2500);
    EXPECT_EQ(stats.tradedVolume, 0);
}

TEST(MarketSimulatorTest, MaintainsStatisticsInvariants) {
    const SimulationConfig config;
    MarketSimulator simulator{config};

    simulator.run(10000);

    const auto& stats = simulator.stats();

    EXPECT_EQ(stats.totalEvents(), simulator.eventCount());

    EXPECT_EQ(
        stats.cancellationAttempts,
        stats.successfulCancellations +
        stats.unsuccessfulCancellations
    );

    EXPECT_GE(stats.tradedVolume, 0);

    EXPECT_LE(
        stats.tradedVolume,
        stats.submittedVolume / 2
    );

    EXPECT_LE(
        stats.unfilledMarketVolume,
        stats.submittedVolume
    );

    EXPECT_GT(stats.trades, 0u);
    EXPECT_GT(stats.tradedVolume, 0);
}

TEST(MarketSimulatorTest, ReproducesStatisticsWithSameSeed) {
    SimulationConfig config;

    config.seed = 987654;

    MarketSimulator first{config};
    MarketSimulator second{config};

    first.run(10000);
    second.run(10000);

    EXPECT_EQ(first.stats(), second.stats());
}

} // namespace
} // namespace riskbook