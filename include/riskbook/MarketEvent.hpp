#pragma once

#include "riskbook/Types.hpp"

#include <optional>

namespace riskbook {
enum class EventType {
    LimitOrder,
    MarketOrder,
    Cancellation
};

struct MarketEvent {
    SequenceNumber sequence{};
    double timestamp{};
    EventType type{EventType::LimitOrder};

    std::optional<Side> side{};
    std::optional<Quantity> quantity{};
    std::optional<Price> limitPrice{};

    bool operator==(const MarketEvent&) const = default;
};

} // namespace riskbook