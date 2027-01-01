#include "riskbook/MarketSimulator.hpp"

#include "riskbook/Order.hpp"

#include <stdexcept>
#include <cmath>
#include <limits>
#include <utility>
#include <span>

namespace riskbook {
MarketSimulator::MarketSimulator(const SimulationConfig& config)
    : generator_(config),
      cancellationEngine_(config.seed ^ 0x9E3779B97F4A7C15ULL) {
}

namespace {

void addVolume(Quantity& total, Quantity amount) {
    if (amount < 0 ||
        total > std::numeric_limits<Quantity>::max() - amount) {
        throw std::overflow_error("Simulation volume overflow");
    }

    total += amount;
}

} // namespace

MarketEvent MarketSimulator::peekNextEvent() {
    if (!pendingEvent_.has_value()) {
        if (generator_.eventCount() >= firstStrategyOrderId_ - 1) {
            throw std::overflow_error(
                "Background order ID range exhausted"
            );
        }

        pendingEvent_ = generator_.next();
    }

    return *pendingEvent_;
}

MarketEvent MarketSimulator::step() {
    const MarketEvent event = peekNextEvent();

    switch (event.type) {
        case EventType::LimitOrder:
        case EventType::MarketOrder:
            processOrder(event);
            break;

        case EventType::Cancellation:
            processCancellation();
            break;
    }

    if (orderBook_.activeOrderCount() != activeOrders_.size()) {
        throw std::logic_error(
            "Active order count mismatch"
        );
    }

    currentTime_ = event.timestamp;

    ++processedEvents_;

    pendingEvent_.reset();

    return event;
}

void MarketSimulator::processOrder(const MarketEvent& event) {
    if (!event.side.has_value() ||
        !event.quantity.has_value()) {
        throw std::logic_error("Order event missing required fields");
    }

    const Order order{
        event.sequence,
        *event.side,
        *event.quantity,
        event.limitPrice
    };

    const auto result = orderBook_.submitOrder(order);

    if (event.type == EventType::LimitOrder) {
        ++stats_.limitOrders;
    } else {
        ++stats_.marketOrders;
    }

    addVolume(stats_.submittedVolume, order.quantity);

    addVolume(
        stats_.tradedVolume,
        result.executedQuantity()
    );

    if (event.type == EventType::MarketOrder) {
        addVolume(
            stats_.unfilledMarketVolume,
            result.canceledQuantity()
        );
    }

    stats_.trades += result.trades().size();

    synchronizeFilledOrders(result);

    if (result.restingQuantity() > 0) {
        if (!activeOrders_.add(order.id)) {
            throw std::logic_error(
                "Failed to register resting order"
            );
        }
    }
}

void MarketSimulator::synchronizeFilledOrders(
    const ExecutionResult& result
) {
    for (const auto& trade : result.trades()) {
        if (!orderBook_.hasOrder(trade.makerOrderId)) {
            if (!activeOrders_.remove(trade.makerOrderId)) {
                throw std::logic_error(
                    "Filled maker missing from active order pool"
                );
            }
        }
    }
}

void MarketSimulator::processCancellation() {
    ++stats_.cancellationAttempts;

    const auto selected =
        activeOrders_.selectRandom(cancellationEngine_);

    if (!selected.has_value()) {
        ++stats_.unsuccessfulCancellations;
        return;
    }

    if (!orderBook_.cancelOrder(*selected)) {
        throw std::logic_error(
            "Selected cancellation order missing from book"
        );
    }

    if (!activeOrders_.remove(*selected)) {
        throw std::logic_error(
            "Canceled order missing from active order pool"
        );
    }

    ++stats_.successfulCancellations;
}

void MarketSimulator::run(SequenceNumber eventCount) {
    for (SequenceNumber i = 0; i < eventCount; ++i) {
        static_cast<void>(step());
    }
}

void MarketSimulator::advanceTo(double targetTime) {
    if (!std::isfinite(targetTime) ||
        targetTime < currentTime_) {
        throw std::invalid_argument(
            "Invalid simulation target time"
        );
    }

    while (peekNextEvent().timestamp <= targetTime) {
        static_cast<void>(step());
    }

    currentTime_ = targetTime;
}

StrategyExecution MarketSimulator::submitStrategyOrder(
    const ScheduledOrder& child
) {
    if (!child.isValid()) {
        throw std::invalid_argument(
            "Invalid scheduled strategy order"
        );
    }

    if (nextStrategyOrderId_ == 0) {
        throw std::overflow_error(
            "Strategy order ID range exhausted"
        );
    }

    const Order order{
        nextStrategyOrderId_,
        child.side,
        child.quantity,
        std::nullopt
    };

    const OrderId assignedId = nextStrategyOrderId_;

    if (assignedId == std::numeric_limits<OrderId>::max()) {
        nextStrategyOrderId_ = 0;
    } else {
        ++nextStrategyOrderId_;
    }

    auto result = orderBook_.submitOrder(order);

    synchronizeFilledOrders(result);

    if (activeOrders_.size() != orderBook_.activeOrderCount()) {
        throw std::logic_error(
            "Active order count mismatch after strategy execution"
        );
    }

    return StrategyExecution{
        child,
        currentTime_,
        std::move(result)
    };
}

RiskSubmission MarketSimulator::submitRiskCheckedChild(
    const ScheduledOrder& child,
    const ParentOrder& parent,
    SequenceNumber attempt,
    ParentProgress progress,
    const Portfolio& current,
    const PreTradeRiskManager& manager,
    std::optional<Price> markCents
) {
    // Invalid requests must produce the evaluator's structured rejection
    // before previewMarketOrder can throw on an invalid side or quantity.
    if (!child.isValid()) {
        return {manager.evaluateChild(parent, child, attempt, progress,
                                      current, std::nullopt, markCents),
                std::nullopt};
    }

    const auto fills = orderBook_.previewMarketOrder(child.side, child.quantity);
    const auto decision = manager.evaluateChild(
        parent, child, attempt, progress, current,
        std::span<const PreviewFill>{fills}, markCents);
    if (!decision.approved()) {
        return {decision, std::nullopt};
    }

    // No event or callback may intervene between preview and matching.
    auto execution = submitStrategyOrder(child);
    const auto& trades = execution.result.trades();
    if (trades.size() != fills.size()) {
        throw std::logic_error("Strategy execution differs from preview length");
    }
    for (std::size_t i = 0; i < trades.size(); ++i) {
        const auto& trade = trades[i];
        const auto& fill = fills[i];
        if (trade.makerOrderId != fill.makerOrderId ||
            trade.price != fill.priceCents || trade.quantity != fill.quantity) {
            throw std::logic_error("Strategy execution differs from preview fill");
        }
    }
    return {decision, std::move(execution)};
}

const OrderBook& MarketSimulator::orderBook() const {
    return orderBook_;
}

SequenceNumber MarketSimulator::eventCount() const {
    return processedEvents_;
}

double MarketSimulator::currentTime() const {
    return currentTime_;
}

std::size_t MarketSimulator::activeOrderCount() const {
    return activeOrders_.size();
}

const SimulationStats& MarketSimulator::stats() const {
    return stats_;
}
} // namespace riskbook