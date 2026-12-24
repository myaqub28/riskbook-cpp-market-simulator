#pragma once

#include "riskbook/ParentOrder.hpp"
#include "riskbook/ScheduledOrder.hpp"

#include <cstddef>
#include <vector>

namespace riskbook {

class TwapStrategy {
public:
    TwapStrategy(
        double durationSeconds,
        std::size_t sliceCount
    );

    [[nodiscard]] double durationSeconds() const;

    [[nodiscard]] std::size_t sliceCount() const;

    [[nodiscard]] double intervalSeconds() const;

    [[nodiscard]] std::vector<ScheduledOrder> generateSchedule(
        const ParentOrder& parent
    ) const;

private:
    double durationSeconds_;
    std::size_t sliceCount_;
};

} // namespace riskbook