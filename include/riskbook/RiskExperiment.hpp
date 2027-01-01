#pragma once

#include "riskbook/ExecutionMetrics.hpp"
#include "riskbook/RiskExecutionSummary.hpp"
#include "riskbook/RiskLimits.hpp"
#include "riskbook/StrategyExperiment.hpp"

#include <cstdint>
#include <optional>

namespace riskbook {

struct RiskExperimentConfig {
    StrategyExperimentConfig strategy{};
    RiskLimits limits{};
    std::int64_t openingCashCents{200000000};

    [[nodiscard]] bool isValid() const {
        return strategy.isValid() && limits.isValid() && openingCashCents >= 0;
    }
};

struct RiskObservation {
    RiskExecutionSummary summary;
    // Parent denial has no execution benchmark. Submitted zero-fill orders
    // retain the measurements available from their execution reports.
    std::optional<ExecutionMetrics> metrics;
    std::int64_t executedNotionalCents;
};

struct RiskExperimentResult {
    std::uint64_t seed;
    RiskObservation immediate;
    RiskObservation twap;
    RiskObservation pov;
};

class RiskExperiment {
public:
    explicit RiskExperiment(const RiskExperimentConfig& config);
    [[nodiscard]] RiskExperimentResult run(std::uint64_t seed) const;

private:
    RiskExperimentConfig config_;
};

} // namespace riskbook
