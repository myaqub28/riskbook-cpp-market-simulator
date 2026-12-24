#pragma once

#include "riskbook/MarketEvent.hpp"
#include "riskbook/SimulationConfig.hpp"

#include <random>

namespace riskbook {

class EventGenerator {
public:
    explicit EventGenerator(const SimulationConfig& config);
    [[nodiscard]] MarketEvent next();
    [[nodiscard]] double currentTime() const;
    [[nodiscard]] SequenceNumber eventCount() const;

private:
    Price referencePrice_{};
    std::mt19937_64 engine_;

    std::exponential_distribution<double> interarrival_;
    std::discrete_distribution<int> eventType_;
    std::bernoulli_distribution buySide_;
    std::uniform_int_distribution<Quantity> quantity_;
    std::uniform_int_distribution<Price> priceOffset_;

    double currentTime_{};
    SequenceNumber eventCount_{};
};

} // namespace riskbook