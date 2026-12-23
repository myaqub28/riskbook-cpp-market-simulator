#pragma once

#include "riskbook/Types.hpp"

namespace riskbook {

struct Trade {
    OrderId makerOrderId{};
    OrderId takerOrderId{};
    Price price{};
    Quantity quantity{};
    Side takerSide{Side::Buy};

    bool operator==(const Trade&) const = default;
};

} // namespace riskbook