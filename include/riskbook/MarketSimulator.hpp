#pragma once

#include "riskbook/ActiveOrderPool.hpp"
#include "riskbook/EventGenerator.hpp"
#include "riskbook/MarketEvent.hpp"
#include "riskbook/OrderBook.hpp"
#include "riskbook/SimulationConfig.hpp"
#include "riskbook/SimulationStats.hpp"
#include "riskbook/ScheduledOrder.hpp"
#include "riskbook/StrategyExecution.hpp"

#include <cstddef>
#include <optional>
#include <random>

namespace riskbook {

class MarketSimulator {
public:
    explicit MarketSimulator(const SimulationConfig& config);

    [[nodiscard]] MarketEvent step();
    [[nodiscard]] MarketEvent peekNextEvent();

    void advanceTo(double targetTime);
    [[nodiscard]] StrategyExecution submitStrategyOrder(
        const ScheduledOrder& child
    );

    void run(SequenceNumber eventCount);

    [[nodiscard]] const OrderBook& orderBook() const;

    [[nodiscard]] SequenceNumber eventCount() const;

    [[nodiscard]] double currentTime() const;

    [[nodiscard]] std::size_t activeOrderCount() const;
    [[nodiscard]] const SimulationStats& stats() const;

private:
    void processOrder(const MarketEvent& event);

    void processCancellation();
    void synchronizeFilledOrders(
        const ExecutionResult& result
    );

    EventGenerator generator_;
    std::optional<MarketEvent> pendingEvent_{};

    double currentTime_{};

    SequenceNumber processedEvents_{};
    static constexpr OrderId firstStrategyOrderId_ =
        OrderId{1} << 63;

    OrderId nextStrategyOrderId_{firstStrategyOrderId_};
    OrderBook orderBook_;
    ActiveOrderPool activeOrders_;
    SimulationStats stats_{};

    std::mt19937_64 cancellationEngine_;
};

} // namespace riskbook