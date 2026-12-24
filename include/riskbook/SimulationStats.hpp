#pragma once

#include "riskbook/Types.hpp"

#include <cstdint>

namespace riskbook {

struct SimulationStats {
    std::uint64_t limitOrders{};
    std::uint64_t marketOrders{};

    std::uint64_t cancellationAttempts{};
    std::uint64_t successfulCancellations{};
    std::uint64_t unsuccessfulCancellations{};

    std::uint64_t trades{};

    Quantity submittedVolume{};
    Quantity tradedVolume{};
    Quantity unfilledMarketVolume{};

    [[nodiscard]] std::uint64_t totalOrders() const {
        return limitOrders + marketOrders;
    }

    [[nodiscard]] std::uint64_t totalEvents() const {
        return totalOrders() + cancellationAttempts;
    }

    bool operator==(const SimulationStats&) const = default;
};

} // namespace riskbook