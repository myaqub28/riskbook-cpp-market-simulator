#pragma once

#include "riskbook/Drawdown.hpp"
#include "riskbook/EquityExperiment.hpp"
#include "riskbook/ExecutionMetrics.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>

namespace riskbook {

struct PortfolioRisk {
    std::size_t samples;
    std::size_t measurable;
    // Includes the opening sample when present. Missing terminal marks stay missing.
    std::optional<EquityObservation> terminal;
    DrawdownMaxima maxima;
    std::size_t completedEpisodes;
    std::size_t completedWithGaps;
    std::optional<double> longestCompletedSeconds;
    std::optional<DrawdownEpisode> openEpisode;

    [[nodiscard]] std::size_t missing() const noexcept { return samples - measurable; }

    [[nodiscard]] std::optional<long double> coverage() const noexcept {
        if (samples == 0) {
            return std::nullopt;
        }
        return static_cast<long double>(measurable) / samples;
    }
};

struct StrategyRisk {
    ExecutionMetrics execution;
    PortfolioRisk portfolio;
};

struct MatchedRisk {
    std::uint64_t seed;
    StrategyRisk immediate;
    StrategyRisk twap;
    StrategyRisk pov;
};

[[nodiscard]] PortfolioRisk summarizeRisk(const EquityCurve& curve);
// Input is one matched run returned by runEquityExperiment.
[[nodiscard]] MatchedRisk summarizeRisk(const MatchedEquity& run);

} // namespace riskbook
