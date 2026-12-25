#include "riskbook/PovStrategy.hpp"

#include <algorithm>
#include <stdexcept>

namespace riskbook {
PovStrategy::PovStrategy(std::int32_t participationBps)
    : participationBps_(participationBps) {
    if (participationBps_ <= 0 ||
        participationBps_ > basisPointScale) {
        throw std::invalid_argument(
            "POV participation rate must be between 1 and 10000 basis points"
        );
    }
}

std::int32_t PovStrategy::participationBps() const noexcept {
    return participationBps_;
}

Quantity PovStrategy::targetQuantity(
    Quantity externalVolume
) const {
    if (externalVolume < 0) {
        throw std::invalid_argument(
            "External trading volume cannot be negative"
        );
    }

    const Quantity quotient =
        externalVolume / basisPointScale;

    const Quantity remainder =
        externalVolume % basisPointScale;

    const Quantity wholeShares =
        quotient * participationBps_;

    const Quantity additionalShares =
        (remainder * participationBps_) / basisPointScale;

    return wholeShares + additionalShares;
}

Quantity PovStrategy::nextChildQuantity(
    Quantity parentQuantity,
    Quantity executedQuantity,
    Quantity externalVolume
) const {
    if (parentQuantity <= 0) {
        throw std::invalid_argument(
            "Parent quantity must be positive"
        );
    }

    if (executedQuantity < 0 ||
        executedQuantity > parentQuantity) {
        throw std::invalid_argument(
            "Executed quantity is outside the parent order range"
        );
    }

    const Quantity target =
        targetQuantity(externalVolume);

    if (executedQuantity >= target) {
        return 0;
    }

    const Quantity remaining =
        parentQuantity - executedQuantity;

    const Quantity required =
        target - executedQuantity;

    return std::min(remaining, required);
}

} // namespace riskbook
