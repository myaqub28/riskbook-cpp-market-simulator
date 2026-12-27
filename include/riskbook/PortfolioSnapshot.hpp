#pragma once

#include "riskbook/Types.hpp"

#include <cstdint>
#include <optional>

namespace riskbook {

// A point-in-time copy. All monetary fields are in cents.
struct PortfolioSnapshot {
    const std::int64_t initialCashCents;
    const std::int64_t cashCents;
    const Quantity position;
    const std::optional<long double> averageEntryCents;
    const long double realizedPnlCents;
    const std::optional<long double> markCents;
    const std::optional<long double> marketValueCents;
    const std::optional<long double> equityCents;
    const std::optional<long double> unrealizedPnlCents;
    const std::optional<long double> totalPnlCents;
};

} // namespace riskbook
