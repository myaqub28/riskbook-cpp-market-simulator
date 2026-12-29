#pragma once

#include "riskbook/EquityCurve.hpp"
#include "riskbook/StrategyExperiment.hpp"

#include <cstddef>
#include <cstdint>

namespace riskbook {

struct StrategyEquity {
    ExecutionReport report;
    EquityCurve curve;
};

struct MatchedEquity {
    std::uint64_t seed;
    StrategyEquity immediate;
    StrategyEquity twap;
    StrategyEquity pov;
};

// One independent account per strategy. The explicit seed overrides the market seed.
[[nodiscard]] MatchedEquity runEquityExperiment(
    const StrategyExperimentConfig& config,
    std::uint64_t seed,
    std::int64_t initialCashCents,
    std::size_t intervals
);

} // namespace riskbook
