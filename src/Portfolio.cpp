#include "riskbook/Portfolio.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace riskbook {
namespace {

std::int64_t checkedAdd(std::int64_t value, std::int64_t delta) {
    using Limits = std::numeric_limits<std::int64_t>;
    if ((delta > 0 && value > Limits::max() - delta) ||
        (delta < 0 && value < Limits::min() - delta)) {
        throw std::overflow_error("Portfolio balance overflow");
    }
    return value + delta;
}

} // namespace

Portfolio::Portfolio(std::int64_t initialCashCents)
    : initialCashCents_(initialCashCents), cashCents_(initialCashCents) {
    if (initialCashCents < 0) {
        throw std::invalid_argument("Negative opening cash");
    }
}

void Portfolio::applyFill(Side side, Price priceCents, Quantity quantity) {
    if (side != Side::Buy && side != Side::Sell) {
        throw std::invalid_argument("Invalid fill side");
    }
    if (priceCents <= 0 || quantity <= 0) {
        throw std::invalid_argument("Fill price and quantity must be positive");
    }
    if (priceCents > std::numeric_limits<std::int64_t>::max() / quantity) {
        throw std::overflow_error("Fill notional overflow");
    }

    const auto notional = priceCents * quantity;
    const bool buy = side == Side::Buy;

    // Validate both balances and stage cost accounting before committing either update.
    const auto nextCash = checkedAdd(cashCents_, buy ? -notional : notional);
    const auto nextPosition = checkedAdd(position_, buy ? quantity : -quantity);

    const auto price = static_cast<long double>(priceCents);
    auto nextEntry = averageEntryCents_;
    auto nextRealized = realizedPnlCents_;

    if (position_ == 0) {
        nextEntry = price;
    } else {
        // Convert first so even the minimum signed position has a safe magnitude.
        const auto held = std::abs(static_cast<long double>(position_));
        const auto filled = static_cast<long double>(quantity);
        const auto entry = averageEntryCents_.value();
        const bool wasLong = position_ > 0;

        if (buy == wasLong) {
            nextEntry = (held * entry + filled * price) / (held + filled);
        } else {
            const auto closed = std::min(held, filled);
            nextRealized += closed * (wasLong ? price - entry : entry - price);

            if (nextPosition == 0) {
                nextEntry.reset();
                // At flat, all gains are realized. Remove accumulated rounding
                // drift using the exact cash ledger. Opening cash is nonnegative.
                nextRealized = nextCash >= 0
                    ? static_cast<long double>(nextCash - initialCashCents_)
                    : static_cast<long double>(nextCash) - initialCashCents_;
            } else if ((nextPosition > 0) != wasLong) {
                nextEntry = price;
            }
        }
    }

    if (!std::isfinite(nextRealized) || (nextEntry && !std::isfinite(*nextEntry))) {
        throw std::overflow_error("Non-finite portfolio accounting result");
    }

    averageEntryCents_ = nextEntry;
    realizedPnlCents_ = nextRealized;
    cashCents_ = nextCash;
    position_ = nextPosition;
}

PortfolioSnapshot Portfolio::snapshot(std::optional<long double> markCents) const {
    if (markCents && (!std::isfinite(*markCents) || *markCents <= 0)) {
        throw std::invalid_argument("Mark must be finite and positive");
    }

    std::optional<long double> marketValue;
    std::optional<long double> equity;
    std::optional<long double> unrealized;
    std::optional<long double> total;

    if (position_ == 0) {
        marketValue = 0.0L;
        equity = static_cast<long double>(cashCents_);
        unrealized = 0.0L;
        total = realizedPnlCents_;
    } else if (markCents) {
        const auto shares = static_cast<long double>(position_);
        const auto cash = static_cast<long double>(cashCents_);
        marketValue = shares * *markCents;
        equity = std::fma(shares, *markCents, cash);
        unrealized = shares * (*markCents - averageEntryCents_.value());
        // Subtract opening cash before adding market value to preserve small
        // gains on accounts with large positive cash balances.
        const auto cashChange = cashCents_ >= 0
            ? static_cast<long double>(cashCents_ - initialCashCents_)
            : cash - initialCashCents_;
        total = std::fma(shares, *markCents, cashChange);

        if (!std::isfinite(*marketValue) || !std::isfinite(*equity) ||
            !std::isfinite(*unrealized) || !std::isfinite(*total)) {
            throw std::overflow_error("Non-finite portfolio valuation");
        }
    }

    return PortfolioSnapshot{
        initialCashCents_, cashCents_, position_, averageEntryCents_,
        realizedPnlCents_, markCents, marketValue, equity, unrealized, total
    };
}

PortfolioSnapshot Portfolio::snapshotFromQuotes(
    std::optional<Price> bidCents,
    std::optional<Price> askCents
) const {
    if ((bidCents && *bidCents <= 0) || (askCents && *askCents <= 0) ||
        (bidCents && askCents && *bidCents >= *askCents)) {
        throw std::invalid_argument("Invalid portfolio quotes");
    }
    if (!bidCents || !askCents) {
        return snapshot();
    }
    return snapshot((static_cast<long double>(*bidCents) +
                     static_cast<long double>(*askCents)) / 2.0L);
}

} // namespace riskbook
