#pragma once

#include "riskbook/Types.hpp"

#include <cstdint>

namespace riskbook {

class Portfolio {
public:
    explicit Portfolio(std::int64_t initialCashCents);

    [[nodiscard]] std::int64_t initialCashCents() const noexcept {
        return initialCashCents_;
    }

    [[nodiscard]] std::int64_t cashCents() const noexcept {
        return cashCents_;
    }

    [[nodiscard]] Quantity position() const noexcept {
        return position_;
    }

    // Apply one owned fill. The caller is responsible for exactly-once delivery.
    void applyFill(Side side, Price priceCents, Quantity quantity);

private:
    std::int64_t initialCashCents_;
    std::int64_t cashCents_;
    Quantity position_{};
};

} // namespace riskbook
