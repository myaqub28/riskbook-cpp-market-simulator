#pragma once

#include "riskbook/Types.hpp"

namespace riskbook {

// One potential trade. Book previews identify the resting order, while
// synthetic risk inputs may omit its ID. No taker ID is allocated.
struct PreviewFill {
    Price priceCents{};
    Quantity quantity{};
    OrderId makerOrderId{};

    bool operator==(const PreviewFill&) const = default;
};

} // namespace riskbook
