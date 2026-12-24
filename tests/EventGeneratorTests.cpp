#include "riskbook/EventGenerator.hpp"

#include <gtest/gtest.h>

#include <cmath>
#include <stdexcept>

namespace riskbook {
namespace {
TEST(EventGeneratorTest, StartsAtZero) {
    const SimulationConfig config;

    const EventGenerator generator{config};

    EXPECT_EQ(generator.eventCount(), 0u);
    EXPECT_DOUBLE_EQ(generator.currentTime(), 0.0);
}

TEST(EventGeneratorTest, RejectsInvalidConfiguration) {
    SimulationConfig config;

    config.arrivalRate = -1.0;

    EXPECT_THROW(
        (EventGenerator{config}),
        std::invalid_argument
    );
}

TEST(EventGeneratorTest, GeneratesSequentialEvents) {
    const SimulationConfig config;

    EventGenerator generator{config};

    for (SequenceNumber i = 1; i <= 100; ++i) {
        const auto event = generator.next();

        EXPECT_EQ(event.sequence, i);
        EXPECT_EQ(generator.eventCount(), i);
    }
}

TEST(EventGeneratorTest, GeneratesNondecreasingTimestamps) {
    const SimulationConfig config;

    EventGenerator generator{config};

    double previousTime = 0.0;

    for (int i = 0; i < 1000; ++i) {
        const auto event = generator.next();

        EXPECT_TRUE(std::isfinite(event.timestamp));
        EXPECT_GE(event.timestamp, previousTime);

        previousTime = event.timestamp;
    }

    EXPECT_GT(generator.currentTime(), 0.0);
}

TEST(EventGeneratorTest, SameSeedProducesSameEvents) {
    SimulationConfig config;

    config.seed = 42;

    EventGenerator first{config};
    EventGenerator second{config};

    for (int i = 0; i < 1000; ++i) {
        const auto firstEvent = first.next();
        const auto secondEvent = second.next();

        EXPECT_EQ(firstEvent, secondEvent);
    }
}

TEST(EventGeneratorTest, RespectsQuantityBounds) {
    SimulationConfig config;

    config.minQuantity = 10;
    config.maxQuantity = 50;

    EventGenerator generator{config};

    for (int i = 0; i < 1000; ++i) {
        const auto event = generator.next();

        if (event.type != EventType::Cancellation) {
            ASSERT_TRUE(event.quantity.has_value());

            EXPECT_GE(*event.quantity, 10);
            EXPECT_LE(*event.quantity, 50);
        }
    }
}

TEST(EventGeneratorTest, GeneratesOnlyMarketOrdersWhenConfigured) {
    SimulationConfig config;

    config.marketOrderProbability = 1.0;
    config.cancellationProbability = 0.0;

    EventGenerator generator{config};

    for (int i = 0; i < 100; ++i) {
        const auto event = generator.next();

        EXPECT_EQ(event.type, EventType::MarketOrder);
        EXPECT_TRUE(event.side.has_value());
        EXPECT_TRUE(event.quantity.has_value());
    }
}

TEST(EventGeneratorTest, GeneratesOnlyLimitOrdersWhenConfigured) {
    SimulationConfig config;

    config.marketOrderProbability = 0.0;
    config.cancellationProbability = 0.0;

    EventGenerator generator{config};

    for (int i = 0; i < 100; ++i) {
        const auto event = generator.next();

        EXPECT_EQ(event.type, EventType::LimitOrder);
        EXPECT_TRUE(event.side.has_value());
        EXPECT_TRUE(event.quantity.has_value());
    }
}

TEST(EventGeneratorTest, GeneratesOnlyCancellationsWhenConfigured) {
    SimulationConfig config;

    config.marketOrderProbability = 0.0;
    config.cancellationProbability = 1.0;

    EventGenerator generator{config};

    for (int i = 0; i < 100; ++i) {
        const auto event = generator.next();

        EXPECT_EQ(event.type, EventType::Cancellation);
        EXPECT_FALSE(event.side.has_value());
        EXPECT_FALSE(event.quantity.has_value());
    }
}

TEST(EventGeneratorTest, RespectsBuyProbability) {
    SimulationConfig config;

    config.buyProbability = 1.0;
    config.cancellationProbability = 0.0;

    EventGenerator generator{config};

    for (int i = 0; i < 100; ++i) {
        const auto event = generator.next();

        ASSERT_TRUE(event.side.has_value());
        EXPECT_EQ(*event.side, Side::Buy);
    }
}

TEST(EventGeneratorTest, GeneratesBuyLimitPricesWithinBounds) {
    SimulationConfig config;

    config.buyProbability = 1.0;
    config.marketOrderProbability = 0.0;
    config.cancellationProbability = 0.0;

    EventGenerator generator{config};

    for (int i = 0; i < 1000; ++i) {
        const auto event = generator.next();

        ASSERT_EQ(event.type, EventType::LimitOrder);
        ASSERT_TRUE(event.limitPrice.has_value());

        EXPECT_GE(
            *event.limitPrice,
            config.referencePrice - config.maxPriceOffset
        );

        EXPECT_LE(*event.limitPrice, config.referencePrice);
    }
}

TEST(EventGeneratorTest, GeneratesSellLimitPricesWithinBounds) {
    SimulationConfig config;

    config.buyProbability = 0.0;
    config.marketOrderProbability = 0.0;
    config.cancellationProbability = 0.0;

    EventGenerator generator{config};

    for (int i = 0; i < 1000; ++i) {
        const auto event = generator.next();

        ASSERT_EQ(event.type, EventType::LimitOrder);
        ASSERT_TRUE(event.limitPrice.has_value());

        EXPECT_GE(*event.limitPrice, config.referencePrice);

        EXPECT_LE(
            *event.limitPrice,
            config.referencePrice + config.maxPriceOffset
        );
    }
}

TEST(EventGeneratorTest, MarketOrdersHaveNoLimitPrice) {
    SimulationConfig config;

    config.marketOrderProbability = 1.0;
    config.cancellationProbability = 0.0;

    EventGenerator generator{config};

    for (int i = 0; i < 100; ++i) {
        const auto event = generator.next();

        EXPECT_EQ(event.type, EventType::MarketOrder);
        EXPECT_FALSE(event.limitPrice.has_value());
    }
}

TEST(EventGeneratorTest, CancellationsHaveNoLimitPrice) {
    SimulationConfig config;

    config.marketOrderProbability = 0.0;
    config.cancellationProbability = 1.0;

    EventGenerator generator{config};

    for (int i = 0; i < 100; ++i) {
        const auto event = generator.next();

        EXPECT_EQ(event.type, EventType::Cancellation);
        EXPECT_FALSE(event.limitPrice.has_value());
    }
}

TEST(EventGeneratorTest, ZeroOffsetUsesReferencePrice) {
    SimulationConfig config;

    config.marketOrderProbability = 0.0;
    config.cancellationProbability = 0.0;
    config.maxPriceOffset = 0;

    EventGenerator generator{config};

    for (int i = 0; i < 100; ++i) {
        const auto event = generator.next();

        ASSERT_TRUE(event.limitPrice.has_value());

        EXPECT_EQ(*event.limitPrice, config.referencePrice);
    }
}

TEST(EventGeneratorTest, UsesConfiguredReferencePrice) {
    SimulationConfig config;

    config.referencePrice = 25075;
    config.maxPriceOffset = 25;
    config.marketOrderProbability = 0.0;
    config.cancellationProbability = 0.0;

    EventGenerator generator{config};

    for (int i = 0; i < 1000; ++i) {
        const auto event = generator.next();

        ASSERT_TRUE(event.limitPrice.has_value());
        ASSERT_TRUE(event.side.has_value());

        if (*event.side == Side::Buy) {
            EXPECT_GE(*event.limitPrice, 25050);
            EXPECT_LE(*event.limitPrice, 25075);
        } else {
            EXPECT_GE(*event.limitPrice, 25075);
            EXPECT_LE(*event.limitPrice, 25100);
        }
    }
}

} // namespace
} // namespace riskbook