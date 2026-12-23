#include "riskbook/OrderBook.hpp"

#include <stdexcept>
#include <algorithm>

namespace riskbook {
ExecutionResult OrderBook::submitOrder(const Order& order) {
    ExecutionResult result{order};
        auto match = [&order, &result](auto& levels) {
        while (!result.fullyFilled() && !levels.empty()) {
            auto it = levels.begin();
            const Price price = it->first;

            if (order.limitPrice) {
                const Price limit = *order.limitPrice;

                if ((order.side == Side::Buy && price > limit) ||
                    (order.side == Side::Sell && price < limit)) {
                    break;
                }
            }

            PriceLevel& level = it->second;
            const Order& maker = level.front();

            const Quantity fill = std::min(
                result.remainingQuantity(),
                maker.quantity
            );

            result.recordTrade(Trade{
                maker.id,
                order.id,
                price,
                fill,
                order.side
            });

            level.fillFront(fill);

            if (level.empty()) {
                levels.erase(it);
            }
        }
    };

    if (order.side == Side::Buy) {
        match(asks_);
    } else {
        match(bids_);
    }

    if (result.restingQuantity() > 0) {
        Order remainder = order;
        remainder.quantity = result.restingQuantity();

        addLimitOrder(remainder);
    }

    return result;
}
void OrderBook::addLimitOrder(const Order& order) {
    if (!order.isValid()) {
        throw std::invalid_argument("Invalid order");
    }

    if (!order.limitPrice) {
        throw std::invalid_argument("Expected a limit order");
    }

    const Price price = *order.limitPrice;

    if (order.side == Side::Buy) {
        const auto ask = bestAsk();

        if (ask && price >= *ask) {
            throw std::invalid_argument(
                "Buy order would cross the spread"
            );
        }
    } else {
        const auto bid = bestBid();

        if (bid && price <= *bid) {
            throw std::invalid_argument(
                "Sell order would cross the spread"
            );
        }
    }

    if (order.side == Side::Buy) {
        auto [it, inserted] =
            bids_.try_emplace(price, price, Side::Buy);

        try {
            it->second.addOrder(order);
        } catch (...) {
            if (inserted) {
                bids_.erase(it);
            }

            throw;
        }
    } else {
        auto [it, inserted] =
            asks_.try_emplace(price, price, Side::Sell);

        try {
            it->second.addOrder(order);
        } catch (...) {
            if (inserted) {
                asks_.erase(it);
            }

            throw;
        }
    }
}

std::optional<Price> OrderBook::bestBid() const {
    if (bids_.empty()) {
        return std::nullopt;
    }

    return bids_.begin()->first;
}

std::optional<Price> OrderBook::bestAsk() const {
    if (asks_.empty()) {
        return std::nullopt;
    }

    return asks_.begin()->first;
}

std::optional<Price> OrderBook::spread() const {
    const auto bid = bestBid();
    const auto ask = bestAsk();

    if (!bid || !ask) {
        return std::nullopt;
    }

    return *ask - *bid;
}

Quantity OrderBook::bidQuantityAt(Price price) const {
    const auto it = bids_.find(price);

    if (it == bids_.end()) {
        return 0;
    }

    return it->second.totalQuantity();
}

Quantity OrderBook::askQuantityAt(Price price) const {
    const auto it = asks_.find(price);

    if (it == asks_.end()) {
        return 0;
    }

    return it->second.totalQuantity();
}

std::size_t OrderBook::bidLevelCount() const {
    return bids_.size();
}

std::size_t OrderBook::askLevelCount() const {
    return asks_.size();
}

bool OrderBook::empty() const {
    return bids_.empty() && asks_.empty();
}

} // namespace riskbook