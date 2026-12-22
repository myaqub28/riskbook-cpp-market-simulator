#pragma once

#include "riskbook/Types.hpp"

#include <optional>

namespace riskbook {

struct Order {
    OrderId id{};
    Side side{Side::Buy};
    Quantity quantity{};
    std::optional<Price> limitPrice{};

    [[nodiscard]] bool isValid() const {
        return id != 0 &&
               quantity > 0 &&
               (!limitPrice || *limitPrice > 0);
    }
};

} // namespace riskbook