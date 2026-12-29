#include "riskbook/PreTradeRiskManager.hpp"

#include <limits>
#include <stdexcept>

namespace riskbook {
namespace {

using Reason = RiskRejectionReason;
using Cents = std::int64_t;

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
    // Fail closed until an account-aware evaluator is available.
    if (limits_.maxLongPosition || limits_.effectiveShortLimit() ||
        limits_.maxGrossExposureCents || limits_.enforceCashBuyingPower) {
        throw std::invalid_argument("Account limits require portfolio evaluation");
    }
}

RiskDecision PreTradeRiskManager::evaluateParent(const ParentOrder& parent) const {
    if (!parent.isValid()) {
        return RiskDecision::parent(parent.id, RiskRejection{Reason::InvalidRequest});
    }
    if (limits_.maxParentQuantity && parent.quantity > *limits_.maxParentQuantity) {
        return RiskDecision::parent(parent.id, RiskRejection{
            Reason::ParentQuantityExceeded, parent.quantity, limits_.maxParentQuantity
        });
    }
    return RiskDecision::parent(parent.id);
}

RiskDecision PreTradeRiskManager::evaluateChild(
    const ParentOrder& parent,
    const ScheduledOrder& child,
    SequenceNumber attempt,
    ParentProgress progress,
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
    const auto admission = evaluateParent(parent);
    if (!admission.approved()) {
        return RiskDecision::child(parent.id, attempt, admission.rejection());
    }
    if (limits_.maxChildQuantity && child.quantity > *limits_.maxChildQuantity) {
        return RiskDecision::child(parent.id, attempt, RiskRejection{
            Reason::ChildQuantityExceeded, child.quantity, limits_.maxChildQuantity
        });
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
