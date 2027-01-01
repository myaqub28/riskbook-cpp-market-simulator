#pragma once

#include "riskbook/Types.hpp"

#include <cstdint>
#include <optional>

namespace riskbook {

enum class RiskRejectionReason {
    InvalidRequest,
    ArithmeticOverflow,
    ParentQuantityExceeded,
    ChildQuantityExceeded,
    ShortSellingDisabled,
    LongPositionExceeded,
    ShortPositionExceeded,
    MissingRiskPrice,
    InvalidRiskPrice,
    PreviewUnavailable,
    ParentNotionalExceeded,
    ChildNotionalExceeded,
    GrossExposureExceeded,
    InsufficientCash
};

struct RiskRejection {
    RiskRejectionReason reason{RiskRejectionReason::InvalidRequest};
    // Shares or cents according to reason. Omit unavailable values.
    std::optional<std::int64_t> measured{};
    std::optional<std::int64_t> allowed{};
};

class RiskDecision {
public:
    // Keep the submitted ID even for a malformed request.
    [[nodiscard]] static constexpr RiskDecision parent(
        OrderId parentId,
        std::optional<RiskRejection> rejection = std::nullopt
    ) noexcept {
        return RiskDecision{parentId, std::nullopt, rejection};
    }

    // The attempt sequence is local to the parent, independent of exchange IDs.
    [[nodiscard]] static constexpr RiskDecision child(
        OrderId parentId,
        SequenceNumber attempt,
        std::optional<RiskRejection> rejection = std::nullopt
    ) noexcept {
        return RiskDecision{parentId, attempt, rejection};
    }

    [[nodiscard]] constexpr bool approved() const noexcept {
        return !rejection_;
    }

    [[nodiscard]] constexpr OrderId parentId() const noexcept {
        return parentId_;
    }

    [[nodiscard]] constexpr std::optional<SequenceNumber>
    childAttempt() const noexcept {
        return childAttempt_;
    }

    [[nodiscard]] constexpr std::optional<RiskRejection>
    rejection() const noexcept {
        return rejection_;
    }

private:
    constexpr RiskDecision(
        OrderId parentId,
        std::optional<SequenceNumber> attempt,
        std::optional<RiskRejection> rejection
    ) noexcept
        : parentId_(parentId), childAttempt_(attempt), rejection_(rejection) {}

    OrderId parentId_;
    std::optional<SequenceNumber> childAttempt_;
    std::optional<RiskRejection> rejection_;
};

} // namespace riskbook
