#pragma once

#include "riskbook/Types.hpp"

#include <cmath>
#include <cstddef>

namespace riskbook {

struct ScheduledOrder {
    OrderId parentId{};
    std::size_t sliceIndex{};
    Side side{Side::Buy};
    Quantity quantity{};
    double scheduledTime{};

    [[nodiscard]] bool isValid() const {
        return parentId != 0 &&
               quantity > 0 &&
               (side == Side::Buy || side == Side::Sell) &&
               std::isfinite(scheduledTime) &&
               scheduledTime >= 0.0;
    }

    bool operator==(const ScheduledOrder&) const = default;
};

} // namespace riskbook