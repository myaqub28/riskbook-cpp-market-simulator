#include "riskbook/TwapStrategy.hpp"

#include <cmath>
#include <stdexcept>
#include <utility>

namespace riskbook {

TwapStrategy::TwapStrategy(
    double durationSeconds,
    std::size_t sliceCount
)
    : durationSeconds_(durationSeconds),
      sliceCount_(sliceCount) {
    if (!std::isfinite(durationSeconds_) ||
        durationSeconds_ <= 0.0) {
        throw std::invalid_argument(
            "TWAP duration must be finite and positive"
        );
    }

    if (sliceCount_ == 0) {
        throw std::invalid_argument(
            "TWAP requires at least one slice"
        );
    }

    if (intervalSeconds() <= 0.0) {
        throw std::invalid_argument(
            "TWAP interval is too small to represent"
        );
    }
}

double TwapStrategy::durationSeconds() const {
    return durationSeconds_;
}

std::size_t TwapStrategy::sliceCount() const {
    return sliceCount_;
}

double TwapStrategy::intervalSeconds() const {
    return durationSeconds_ /
           static_cast<double>(sliceCount_);
}

std::vector<ScheduledOrder> TwapStrategy::generateSchedule(
    const ParentOrder& parent
) const {
    if (!parent.isValid()) {
        throw std::invalid_argument(
            "Invalid TWAP parent order"
        );
    }

    if (std::cmp_greater(sliceCount_, parent.quantity)) {
        throw std::invalid_argument(
            "Slice count exceeds parent order quantity"
        );
    }

    const Quantity slices =
        static_cast<Quantity>(sliceCount_);

    const Quantity baseQuantity =
        parent.quantity / slices;

    const Quantity remainder =
        parent.quantity % slices;

    const double interval = intervalSeconds();

    std::vector<ScheduledOrder> schedule;

    schedule.reserve(sliceCount_);

    for (std::size_t i = 0; i < sliceCount_; ++i) {
        const Quantity extraShare =
            std::cmp_less(i, remainder) ? 1 : 0;

        const Quantity childQuantity =
            baseQuantity + extraShare;

        const double scheduledTime =
            static_cast<double>(i) * interval;

        if (!std::isfinite(scheduledTime) ||
            scheduledTime >= durationSeconds_ ||
            (!schedule.empty() &&
             scheduledTime <= schedule.back().scheduledTime)) {
            throw std::overflow_error(
                "Invalid TWAP submission time"
            );
        }

        schedule.push_back(
            ScheduledOrder{
                parent.id,
                i,
                parent.side,
                childQuantity,
                scheduledTime
            }
        );
    }

    return schedule;
}

} // namespace riskbook
