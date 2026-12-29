#pragma once

#include "riskbook/Types.hpp"

#include <cstdint>
#include <optional>

namespace riskbook {

// An absent cap disables that check. Zero is an active limit.
struct RiskLimits {
    std::optional<Quantity> maxParentQuantity{};
    std::optional<Quantity> maxChildQuantity{};
    std::optional<Quantity> maxLongPosition{};
    std::optional<Quantity> maxShortPosition{};
    std::optional<std::int64_t> maxParentNotionalCents{};
    std::optional<std::int64_t> maxChildNotionalCents{};
    std::optional<std::int64_t> maxGrossExposureCents{};
    bool enforceCashBuyingPower{false};
    bool allowShortSelling{true};

    [[nodiscard]] constexpr bool isValid() const noexcept {
        return maxParentQuantity.value_or(0) >= 0 &&
               maxChildQuantity.value_or(0) >= 0 &&
               maxLongPosition.value_or(0) >= 0 &&
               maxShortPosition.value_or(0) >= 0 &&
               maxParentNotionalCents.value_or(0) >= 0 &&
               maxChildNotionalCents.value_or(0) >= 0 &&
               maxGrossExposureCents.value_or(0) >= 0;
    }

    [[nodiscard]] constexpr bool unrestricted() const noexcept {
        return !maxParentQuantity && !maxChildQuantity &&
               !maxLongPosition && !maxShortPosition &&
               !maxParentNotionalCents && !maxChildNotionalCents &&
               !maxGrossExposureCents && !enforceCashBuyingPower &&
               allowShortSelling;
    }

    [[nodiscard]] constexpr std::optional<Quantity>
    effectiveShortLimit() const noexcept {
        return allowShortSelling ? maxShortPosition : std::optional<Quantity>{0};
    }
};

} // namespace riskbook
