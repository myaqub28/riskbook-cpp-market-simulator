#pragma once

#include "riskbook/ExecutionExperiment.hpp"
#include "riskbook/ExecutionReport.hpp"
#include "riskbook/StrategyComparison.hpp"

#include <cstddef>
#include <cstdint>

namespace riskbook {

struct StrategyExperimentConfig {
    ExecutionExperimentConfig execution{};

    std::int32_t participationBps{1000};

    std::size_t povObservations{12};

    [[nodiscard]] bool isValid() const;
};

struct StrategyReports {
    ExecutionReport immediate;
    ExecutionReport twap;
    ExecutionReport pov;
};

class StrategyExperiment {
public:
    explicit StrategyExperiment(
        const StrategyExperimentConfig& config
    );

    [[nodiscard]] StrategyReports runReports(std::uint64_t seed) const;

    [[nodiscard]] StrategyComparison run(
        std::uint64_t seed
    ) const;

private:
    StrategyExperimentConfig config_;
};

} // namespace riskbook