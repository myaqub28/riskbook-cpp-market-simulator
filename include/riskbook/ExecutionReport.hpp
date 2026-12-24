#pragma once

#include "riskbook/ParentOrder.hpp"
#include "riskbook/StrategyExecution.hpp"

#include <optional>
#include <vector>

namespace riskbook {

struct ExecutionReport {
    ParentOrder parent;

    double startTime{};
    double endTime{};

    std::optional<Price> arrivalBid{};
    std::optional<Price> arrivalAsk{};

    std::vector<StrategyExecution> executions;
};

} // namespace riskbook