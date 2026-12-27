#pragma once

#include "riskbook/EquityObservation.hpp"

#include <cstddef>
#include <deque>

namespace riskbook {

// One continuous account path. The caller owns account and seed identity.
class EquityCurve {
public:
    void append(const EquityObservation& observation);

    [[nodiscard]] bool empty() const noexcept { return samples_.empty(); }
    [[nodiscard]] std::size_t size() const noexcept { return samples_.size(); }
    [[nodiscard]] std::size_t measurableCount() const noexcept;
    [[nodiscard]] std::size_t missingCount() const noexcept { return size() - measurableCount(); }

    // References remain valid across appends. Invalid indices throw std::out_of_range.
    [[nodiscard]] const EquityObservation& at(std::size_t index) const {
        return samples_.at(index);
    }

private:
    std::deque<EquityObservation> samples_;
};

} // namespace riskbook
