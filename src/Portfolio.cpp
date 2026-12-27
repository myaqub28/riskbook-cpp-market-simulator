#include "riskbook/Portfolio.hpp"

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

    // Validate both balances before committing either update.
    const auto nextCash = checkedAdd(cashCents_, buy ? -notional : notional);
    const auto nextPosition = checkedAdd(position_, buy ? quantity : -quantity);

    cashCents_ = nextCash;
    position_ = nextPosition;
}

} // namespace riskbook
