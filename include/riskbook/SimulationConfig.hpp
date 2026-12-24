#pragma once

#include "riskbook/Types.hpp"

#include <cmath>
#include <limits>
#include <cstdint>

namespace riskbook {

struct SimulationConfig {
    std::uint64_t seed{42};

    Price referencePrice{10000};

    Quantity minQuantity{1};
    Quantity maxQuantity{100};

    double arrivalRate{100.0};

    double buyProbability{0.50};
    double marketOrderProbability{0.25};
    double cancellationProbability{0.15};

    Price maxPriceOffset{10};

    [[nodiscard]] double limitOrderProbability() const {
        return 1.0 - (marketOrderProbability + cancellationProbability);
    }

    [[nodiscard]] bool isValid() const {
        return referencePrice > 0 &&
               minQuantity > 0 &&
               maxQuantity >= minQuantity &&
               std::isfinite(arrivalRate) &&
               arrivalRate > 0.0 &&
               isProbability(buyProbability) &&
               isProbability(marketOrderProbability) &&
               isProbability(cancellationProbability) &&
               marketOrderProbability + cancellationProbability <= 1.0 &&
               maxPriceOffset >= 0 &&
               maxPriceOffset < referencePrice &&
               referencePrice <=
               std::numeric_limits<Price>::max() - maxPriceOffset;
    }

    private:
    [[nodiscard]] static bool isProbability(double value) {
        return std::isfinite(value) &&
               value >= 0.0 &&
               value <= 1.0;
    }
};

} // namespace riskbook