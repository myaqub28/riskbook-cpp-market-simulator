#pragma once

#include "riskbook/Types.hpp"

#include <cstdint>

namespace riskbook {

class PovStrategy {
public:
    explicit PovStrategy(std::int32_t participationBps);

    [[nodiscard]] std::int32_t participationBps() const noexcept;

    [[nodiscard]] Quantity targetQuantity(
        Quantity externalVolume
    ) const;

    [[nodiscard]] Quantity nextChildQuantity(
        Quantity parentQuantity,
        Quantity executedQuantity,
        Quantity externalVolume
    ) const;

private:
    static constexpr Quantity basisPointScale = 10000;

    std::int32_t participationBps_;
};

} // namespace riskbook