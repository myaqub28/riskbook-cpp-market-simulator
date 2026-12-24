#include "riskbook/EventGenerator.hpp"

#include <cmath>
#include <limits>
#include <stdexcept>

namespace riskbook {
EventGenerator::EventGenerator(const SimulationConfig& config)
    : referencePrice_(config.referencePrice),
      engine_(config.seed) {
    if (!config.isValid()) {
        throw std::invalid_argument("Invalid simulation configuration");
    }
    interarrival_ = std::exponential_distribution<double>(config.arrivalRate);
    eventType_ = std::discrete_distribution<int>{
        config.limitOrderProbability(),
        config.marketOrderProbability,
        config.cancellationProbability
    };
    buySide_ = std::bernoulli_distribution(config.buyProbability);
    quantity_ = std::uniform_int_distribution<Quantity>(
        config.minQuantity,
        config.maxQuantity
    );
    priceOffset_ = std::uniform_int_distribution<Price>(0, config.maxPriceOffset);
}

MarketEvent EventGenerator::next() {
    if (eventCount_ == std::numeric_limits<SequenceNumber>::max()) {
        throw std::overflow_error("Event sequence overflow");
    }
    const double waitingTime = interarrival_(engine_);
    const double nextTime = currentTime_ + waitingTime;
    if (!std::isfinite(nextTime)) {
        throw std::overflow_error("Simulation timestamp overflow");
    }
    currentTime_ = nextTime;
    ++eventCount_;
    MarketEvent event{};

    event.sequence = eventCount_;
    event.timestamp = currentTime_;
    const int type = eventType_(engine_);

    if (type == 0) {
        event.type = EventType::LimitOrder;
    } else if (type == 1) {
        event.type = EventType::MarketOrder;
    } else {
        event.type = EventType::Cancellation;
    }
    if (event.type != EventType::Cancellation) {
        event.side = buySide_(engine_) ? Side::Buy : Side::Sell;
        event.quantity = quantity_(engine_);
    }
    if (event.type == EventType::LimitOrder) {
    const Price offset = priceOffset_(engine_);

    if (*event.side == Side::Buy) {
        event.limitPrice = referencePrice_ - offset;
    } else {
        event.limitPrice = referencePrice_ + offset;
    }
}
    return event;
}

double EventGenerator::currentTime() const {
    return currentTime_;
}

SequenceNumber EventGenerator::eventCount() const {
    return eventCount_;
}
} // namespace riskbook