#include "riskbook/Drawdown.hpp"

#include <cmath>
#include <cstddef>
#include <stdexcept>

namespace riskbook {

std::vector<DrawdownPoint> calculateDrawdowns(const EquityCurve& curve) {
    std::vector<DrawdownPoint> points;
    points.reserve(curve.size());
    std::optional<EquityPeak> peak;

    for (std::size_t i = 0; i < curve.size(); ++i) {
        const auto& sample = curve.at(i);
        const auto equity = sample.snapshot.equityCents;
        std::optional<long double> decline;
        if (equity) {
            // Equal highs restart the clock for the next decline.
            if (!peak || *equity >= peak->equityCents) {
                peak = EquityPeak{sample.timeSeconds, *equity};
            }
            decline = peak->equityCents - *equity;
            if (!std::isfinite(*decline)) {
                throw std::overflow_error("Absolute drawdown exceeds representable range");
            }
        }
        points.push_back({sample.timeSeconds, peak, decline});
    }
    return points;
}

} // namespace riskbook
