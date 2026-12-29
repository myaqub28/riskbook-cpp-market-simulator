#pragma once

#include "riskbook/EquityCurve.hpp"
#include "riskbook/ExecutionReport.hpp"
#include "riskbook/SimulationConfig.hpp"

#include <cstddef>
#include <cstdint>

namespace riskbook {

// Replay one report from a fresh market using its original configuration and seed.
// A positive warmup allows a separate flat opening sample at simulator time zero.
// The execution grid includes both endpoints, after all orders at each timestamp.
[[nodiscard]] EquityCurve replayEquity(
    const SimulationConfig& market,
    const ExecutionReport& report,
    std::int64_t initialCashCents,
    std::size_t intervals
);

} // namespace riskbook
