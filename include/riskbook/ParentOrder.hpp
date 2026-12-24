#pragma once

#include "riskbook/Types.hpp"

namespace riskbook {

struct ParentOrder {
    OrderId id{};
    Side side{Side::Buy};
    Quantity quantity{};

    [[nodiscard]] bool isValid() const {
        return id != 0 &&
               quantity > 0 &&
               (side == Side::Buy || side == Side::Sell);
    }

    bool operator==(const ParentOrder&) const = default;
};

} // namespace riskbook