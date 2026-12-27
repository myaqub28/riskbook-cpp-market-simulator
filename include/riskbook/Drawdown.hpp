#pragma once

#include "riskbook/EquityCurve.hpp"

#include <optional>
#include <vector>

namespace riskbook {

struct EquityPeak {
    double timeSeconds;
    long double equityCents;
};

struct DrawdownPoint {
    double timeSeconds;
    std::optional<EquityPeak> peak;
    std::optional<long double> absoluteCents;
};

// One point per sample. Missing marks retain the last peak but have no decline.
// Throws std::overflow_error if a decline cannot be represented.
[[nodiscard]] std::vector<DrawdownPoint> calculateDrawdowns(const EquityCurve& curve);

} // namespace riskbook
