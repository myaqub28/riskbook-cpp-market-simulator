#pragma once

#include <cstdint>

namespace riskbook {

using OrderId = std::uint64_t;
using Price = std::int64_t;
using Quantity = std::int64_t;
using SequenceNumber = std::uint64_t;

enum class Side {
    Buy,
    Sell
};

} // namespace riskbook