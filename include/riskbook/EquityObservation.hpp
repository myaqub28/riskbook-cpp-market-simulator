#pragma once

#include "riskbook/PortfolioSnapshot.hpp"

#include <cmath>
#include <stdexcept>

namespace riskbook {

// One sample on the simulator clock. Ordering is a property of the history.
struct EquityObservation {
    const double timeSeconds;
    const PortfolioSnapshot snapshot;

    EquityObservation(double seconds, const PortfolioSnapshot& sample)
        : timeSeconds(seconds), snapshot(sample) {
        if (!std::isfinite(seconds) || seconds < 0.0) {
            throw std::invalid_argument("Observation time must be finite and nonnegative");
        }
        if (sample.equityCents && !std::isfinite(*sample.equityCents)) {
            throw std::invalid_argument("Observed equity must be finite when present");
        }
    }
};

} // namespace riskbook
