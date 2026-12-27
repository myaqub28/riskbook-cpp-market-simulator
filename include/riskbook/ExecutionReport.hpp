#pragma once

#include "riskbook/ParentOrder.hpp"
#include "riskbook/StrategyExecution.hpp"

#include <optional>
#include <vector>

namespace riskbook {

enum class SubmissionPolicy {
    FixedSchedule,
    RetryUnfilled
};

struct ExecutionReport {
    ParentOrder parent;

    double startTime{};
    double endTime{};

    std::optional<Price> arrivalBid{};
    std::optional<Price> arrivalAsk{};

    std::vector<StrategyExecution> executions;

    SubmissionPolicy submissionPolicy{
        SubmissionPolicy::FixedSchedule
    };

    std::optional<Quantity> externalTradedVolume{};

    std::optional<Price> terminalBid{};
    std::optional<Price> terminalAsk{};
};

} // namespace riskbook