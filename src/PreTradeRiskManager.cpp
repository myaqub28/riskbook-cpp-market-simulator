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
    const RiskLimits& limits, Quantity held, Side side, Quantity requested,
    Quantity& projected
) {
    using Bounds = std::numeric_limits<Quantity>;
    const bool buy = side == Side::Buy;
    if ((buy && held > Bounds::max() - requested) ||
        (!buy && held < Bounds::min() + requested)) {
        return RiskRejection{Reason::ArithmeticOverflow};
    }
    projected = buy ? held + requested : held - requested;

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

std::optional<RiskRejection> checkMark(
    const RiskLimits& limits, std::optional<Price> mark
) {
    if (!limits.maxGrossExposureCents) {
        return std::nullopt;
    }
    if (!mark) {
        return RiskRejection{Reason::MissingRiskPrice};
    }
    if (*mark <= 0) {
        return RiskRejection{Reason::InvalidRiskPrice};
    }
    return std::nullopt;
}

std::uint64_t magnitude(Quantity q) {
    // Avoid negating the minimum signed value.
    return q < 0 ? static_cast<std::uint64_t>(-(q + 1)) + 1
                 : static_cast<std::uint64_t>(q);
}

// Both positions use the same validated mark, so shares determine which
// exposure is smaller even when the current dollar value exceeds int64.
std::optional<RiskRejection> checkExposure(
    Quantity held, Quantity projected, Price mark, Cents cap
) {
    const auto shares = magnitude(projected);
    if (shares < magnitude(held)) {
        return std::nullopt;
    }
    if (shares > static_cast<std::uint64_t>(std::numeric_limits<Cents>::max() / mark)) {
        return RiskRejection{Reason::ArithmeticOverflow};
    }
    const auto exposure = static_cast<Cents>(shares) * mark;
    if (exposure > cap) {
        return RiskRejection{Reason::GrossExposureExceeded, exposure, cap};
    }
    return std::nullopt;
}

std::optional<RiskRejection> checkCash(
    Side side, Cents cash, Cents value, bool enforce
) {
    using Bounds = std::numeric_limits<Cents>;
    if ((side == Side::Buy && cash < Bounds::min() + value) ||
        (side == Side::Sell && cash > Bounds::max() - value)) {
        return RiskRejection{Reason::ArithmeticOverflow};
    }
    // An empty sweep does not debit an already overdrawn account.
    if (enforce && side == Side::Buy && value > 0 && value > cash) {
        return RiskRejection{Reason::InsufficientCash, value, cash};
    }
    return std::nullopt;
}

bool validPreviewQuantities(Quantity remaining, std::span<const PreviewFill> fills) {
    for (const auto& fill : fills) {
        if (fill.quantity <= 0 || fill.quantity > remaining) {
            return false;
        }
        remaining -= fill.quantity;
    }
    return true;
}

std::optional<RiskRejection> checkNotional(
    const RiskLimits& limits,
    Cents prior,
    std::span<const PreviewFill> fills,
    Cents& value
) {
    constexpr auto maximum = std::numeric_limits<Cents>::max();
    value = 0;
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
}

RiskDecision PreTradeRiskManager::evaluateParent(
    const ParentOrder& parent, const Portfolio& opening,
    std::optional<Price> markCents
) const {
    if (!parent.isValid()) {
        return RiskDecision::parent(parent.id, RiskRejection{Reason::InvalidRequest});
    }
    if (auto failure = checkParentQuantity(limits_, parent.quantity)) {
        return RiskDecision::parent(parent.id, failure);
    }
    Quantity projected{};
    if (auto failure = checkPosition(limits_, opening.position(), parent.side,
                                     parent.quantity, projected)) {
        return RiskDecision::parent(parent.id, failure);
    }
    if (auto failure = checkMark(limits_, markCents)) {
        return RiskDecision::parent(parent.id, failure);
    }
    if (limits_.maxGrossExposureCents) {
        return RiskDecision::parent(parent.id, checkExposure(
            opening.position(), projected, *markCents, *limits_.maxGrossExposureCents));
    }
    return RiskDecision::parent(parent.id);
}

RiskDecision PreTradeRiskManager::evaluateChild(
    const ParentOrder& parent,
    const ScheduledOrder& child,
    SequenceNumber attempt,
    ParentProgress progress,
    const Portfolio& current,
    std::optional<std::span<const PreviewFill>> preview,
    std::optional<Price> markCents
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
        child.quantity > parent.quantity - filled ||
        (preview && !validPreviewQuantities(child.quantity, *preview))) {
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
    Quantity projected{};
    if (auto failure = checkPosition(limits_, current.position(), child.side,
                                     child.quantity, projected)) {
        return RiskDecision::child(parent.id, attempt, failure);
    }
    if (auto failure = checkMark(limits_, markCents)) {
        return RiskDecision::child(parent.id, attempt, failure);
    }
    if (!preview && (limits_.maxParentNotionalCents ||
                     limits_.maxChildNotionalCents || limits_.enforceCashBuyingPower)) {
        return reject(Reason::PreviewUnavailable);
    }
    Cents value{};
    if (preview) {
        if (auto failure = checkNotional(limits_, prior, *preview, value)) {
            return RiskDecision::child(parent.id, attempt, failure);
        }
    }
    if (limits_.maxGrossExposureCents) {
        if (auto failure = checkExposure(current.position(), projected, *markCents,
                                         *limits_.maxGrossExposureCents)) {
            return RiskDecision::child(parent.id, attempt, failure);
        }
    }
    return RiskDecision::child(parent.id, attempt, checkCash(
        child.side, current.cashCents(), value, limits_.enforceCashBuyingPower));
}

} // namespace riskbook
