#include "riskbook/PreTradeRiskManager.hpp"

#include <limits>
#include <stdexcept>

namespace riskbook {
namespace {

using Reason = RiskRejectionReason;
using Cents = std::int64_t;

std::optional<RiskRejection> checkParentQuantity(
    const RiskLimits& limits, Quantity quantity
) {
    if (limits.maxParentQuantity && quantity > *limits.maxParentQuantity) {
        return RiskRejection{Reason::ParentQuantityExceeded, quantity,
                             limits.maxParentQuantity};
    }
    return std::nullopt;
}

// Call only after validating the side and positive requested quantity.
std::optional<RiskRejection> checkPosition(
    const RiskLimits& limits, Quantity held, Side side, Quantity requested
) {
    using Bounds = std::numeric_limits<Quantity>;
    const bool buy = side == Side::Buy;
    if ((buy && held > Bounds::max() - requested) ||
        (!buy && held < Bounds::min() + requested)) {
        return RiskRejection{Reason::ArithmeticOverflow};
    }
    const Quantity projected = buy ? held + requested : held - requested;

    // Only an increase on the destination side can create or worsen a breach.
    if (projected > 0 && projected > held && limits.maxLongPosition &&
        projected > *limits.maxLongPosition) {
        return RiskRejection{Reason::LongPositionExceeded, projected,
                             limits.maxLongPosition};
    }
    const auto cap = limits.effectiveShortLimit();
    if (projected < 0 && projected < held && cap && projected < -*cap) {
        // The magnitude of INT64_MIN cannot fit in a signed diagnostic.
        std::optional<Quantity> magnitude;
        if (projected != Bounds::min()) {
            magnitude = -projected;
        }
        return RiskRejection{limits.allowShortSelling
                                 ? Reason::ShortPositionExceeded
                                 : Reason::ShortSellingDisabled,
                             magnitude, cap};
    }
    return std::nullopt;
}

std::optional<RiskRejection> checkNotional(
    const RiskLimits& limits,
    Quantity requested,
    Cents prior,
    std::span<const PreviewFill> fills
) {
    constexpr auto maximum = std::numeric_limits<Cents>::max();
    Quantity remaining = requested;
    Cents value = 0;
    for (const auto& fill : fills) {
        if (fill.quantity <= 0 || fill.quantity > remaining) {
            return RiskRejection{Reason::InvalidRequest};
        }
        remaining -= fill.quantity;
    }

    for (const auto& fill : fills) {
        if (fill.priceCents <= 0) {
            return RiskRejection{Reason::InvalidRiskPrice};
        }
    }

    for (const auto& fill : fills) {
        // Bound both the product and its addition before evaluating either.
        if (fill.quantity > (maximum - value) / fill.priceCents) {
            return RiskRejection{Reason::ArithmeticOverflow};
        }
        value += fill.quantity * fill.priceCents;
    }
    if (prior > maximum - value) {
        return RiskRejection{Reason::ArithmeticOverflow};
    }
    const Cents total = prior + value;
    if (limits.maxParentNotionalCents && total > *limits.maxParentNotionalCents) {
        return RiskRejection{Reason::ParentNotionalExceeded, total,
                             limits.maxParentNotionalCents};
    }
    if (limits.maxChildNotionalCents && value > *limits.maxChildNotionalCents) {
        return RiskRejection{Reason::ChildNotionalExceeded, value,
                             limits.maxChildNotionalCents};
    }
    return std::nullopt;
}

} // namespace

PreTradeRiskManager::PreTradeRiskManager(RiskLimits limits) : limits_(limits) {
    if (!limits_.isValid()) {
        throw std::invalid_argument("Negative risk limit");
    }
    if (limits_.maxGrossExposureCents || limits_.enforceCashBuyingPower) {
        throw std::invalid_argument("Exposure and cash checks are not yet supported");
    }
}

RiskDecision PreTradeRiskManager::evaluateParent(
    const ParentOrder& parent, const Portfolio& opening
) const {
    if (!parent.isValid()) {
        return RiskDecision::parent(parent.id, RiskRejection{Reason::InvalidRequest});
    }
    if (auto failure = checkParentQuantity(limits_, parent.quantity)) {
        return RiskDecision::parent(parent.id, failure);
    }
    return RiskDecision::parent(parent.id,
        checkPosition(limits_, opening.position(), parent.side, parent.quantity));
}

RiskDecision PreTradeRiskManager::evaluateChild(
    const ParentOrder& parent,
    const ScheduledOrder& child,
    SequenceNumber attempt,
    ParentProgress progress,
    const Portfolio& current,
    std::optional<std::span<const PreviewFill>> preview
) const {
    const auto reject = [&](Reason reason) {
        return RiskDecision::child(parent.id, attempt, RiskRejection{reason});
    };
    const auto filled = progress.executedQuantity;
    const auto prior = progress.executedNotionalCents;
    // Positive integer-cent prices imply at least one cent per executed share.
    if (!parent.isValid() || !child.isValid() || child.parentId != parent.id ||
        child.side != parent.side || filled < 0 || filled > parent.quantity ||
        prior < filled || (filled == 0 && prior != 0) ||
        child.quantity > parent.quantity - filled) {
        return reject(Reason::InvalidRequest);
    }
    // The current position already includes earlier fills. Reapplying the
    // full parent quantity here would double-count those shares.
    if (auto failure = checkParentQuantity(limits_, parent.quantity)) {
        return RiskDecision::child(parent.id, attempt, failure);
    }
    if (limits_.maxChildQuantity && child.quantity > *limits_.maxChildQuantity) {
        return RiskDecision::child(parent.id, attempt, RiskRejection{
            Reason::ChildQuantityExceeded, child.quantity, limits_.maxChildQuantity
        });
    }
    if (auto failure = checkPosition(limits_, current.position(), child.side,
                                     child.quantity)) {
        return RiskDecision::child(parent.id, attempt, failure);
    }
    if (!preview) {
        if (limits_.maxParentNotionalCents || limits_.maxChildNotionalCents) {
            return reject(Reason::PreviewUnavailable);
        }
        return RiskDecision::child(parent.id, attempt);
    }
    return RiskDecision::child(parent.id, attempt,
        checkNotional(limits_, child.quantity, prior, *preview));
}

} // namespace riskbook
