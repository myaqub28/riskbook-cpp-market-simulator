#include "riskbook/EquityCurve.hpp"

#include <algorithm>
#include <stdexcept>

namespace riskbook {

void EquityCurve::append(const EquityObservation& observation) {
    if (!empty()) {
        if (observation.timeSeconds <= samples_.back().timeSeconds) {
            throw std::invalid_argument("Equity sample times must strictly increase");
        }
        if (observation.snapshot.initialCashCents != samples_.front().snapshot.initialCashCents) {
            throw std::invalid_argument("Opening capital changed within an equity history");
        }
    }
    samples_.push_back(observation);
}

std::size_t EquityCurve::measurableCount() const noexcept {
    return static_cast<std::size_t>(std::count_if(
        samples_.begin(), samples_.end(), [](const EquityObservation& observation) {
            return observation.snapshot.equityCents.has_value();
        }));
}

} // namespace riskbook
