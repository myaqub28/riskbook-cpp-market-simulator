#pragma once

#include "riskbook/ExecutionReport.hpp"

#include <cstddef>
#include <optional>

namespace riskbook {

struct ExecutionMetrics {
    Quantity requestedQuantity{};
    Quantity executedQuantity{};
    Quantity unfilledQuantity{};

    std::size_t childOrderCount{};
    std::size_t tradeCount{};

    double fillRate{};

    std::optional<long double> averageExecutionPrice{};
    std::optional<long double> arrivalMidpoint{};
    std::optional<long double> executionCostDollars{};
    std::optional<long double> executionCostBps{};

    std::optional<Quantity> externalTradedVolume{};
    std::optional<long double> realizedParticipationRate{};

    std::optional<long double> terminalMidpoint{};

    std::optional<long double> opportunityCostDollars{};
    std::optional<long double> opportunityCostBps{};

    std::optional<long double> implementationShortfallDollars{};
    std::optional<long double> implementationShortfallBps{};

    [[nodiscard]] static ExecutionMetrics calculate(
        const ExecutionReport& report
    );
};

} // namespace riskbook