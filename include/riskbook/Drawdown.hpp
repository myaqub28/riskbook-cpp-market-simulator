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
    // Fraction of a positive peak. Multiply by 100 for percentage display.
    std::optional<long double> relative{};
};

struct DrawdownMaxima {
    // Each point records the trough time and its own associated peak.
    std::optional<DrawdownPoint> absolute;
    std::optional<DrawdownPoint> relative;
};

// One point per sample. Missing marks retain the last peak but have no decline.
// Throws std::overflow_error if a decline cannot be represented.
[[nodiscard]] std::vector<DrawdownPoint> calculateDrawdowns(const EquityCurve& curve);

// First occurrence wins ties. An ineligible metric has no maximum.
// Uses the same overflow checks as calculateDrawdowns.
[[nodiscard]] DrawdownMaxima maximumDrawdowns(const EquityCurve& curve);

struct DrawdownEpisode {
    EquityPeak peak;
    double firstUnderwaterSeconds;
    double troughSeconds;
    long double troughEquityCents;
    double lastMeasurableSeconds;
    std::optional<double> recoverySeconds;
    bool hasMissingSamples;

    [[nodiscard]] double peakToTroughSeconds() const noexcept {
        return troughSeconds - peak.timeSeconds;
    }

    // For an open episode, age stops at the last measurable sample.
    [[nodiscard]] double elapsedSeconds() const noexcept {
        return lastMeasurableSeconds - peak.timeSeconds;
    }

    [[nodiscard]] std::optional<double> troughToRecoverySeconds() const noexcept {
        if (!recoverySeconds) {
            return std::nullopt;
        }
        return *recoverySeconds - troughSeconds;
    }
};

struct DrawdownHistory {
    std::vector<DrawdownEpisode> completed;
    std::optional<DrawdownEpisode> open;
    std::optional<double> longestCompletedSeconds;
};

// Recovery is the first observed return to or above the episode peak.
[[nodiscard]] DrawdownHistory drawdownEpisodes(const EquityCurve& curve);

} // namespace riskbook
