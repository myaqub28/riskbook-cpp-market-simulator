#pragma once

#include "riskbook/ExecutionComparison.hpp"
#include "riskbook/SimulationConfig.hpp"
#include "riskbook/Types.hpp"

#include <cstddef>
#include <cstdint>

namespace riskbook {
struct ExecutionExperimentConfig {
    SimulationConfig market{};

    Side side{Side::Buy};

    Quantity parentQuantity{10000};

    double warmupSeconds{60.0};

    double executionSeconds{120.0};

    std::size_t twapSlices{12};

    [[nodiscard]] bool isValid() const;
};

class ExecutionExperiment {
public:
    explicit ExecutionExperiment(
        const ExecutionExperimentConfig& config
    );

    [[nodiscard]] ExecutionComparison run(
        std::uint64_t seed
    ) const;

private:
    ExecutionExperimentConfig config_;
};

} // namespace riskbook