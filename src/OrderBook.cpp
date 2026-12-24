#include "riskbook/OrderBook.hpp"

#include <stdexcept>
#include <algorithm>

namespace riskbook {
ExecutionResult OrderBook::submitOrder(const Order& order) {
    ExecutionResult result{order};
    if (hasOrder(order.id)) {
        throw std::invalid_argument("Duplicate active order ID");
    }
        auto match = [this, &order, &result](auto& levels) {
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

            const OrderId makerId = maker.id;
            const bool makerFilled = fill == maker.quantity;

            level.fillFront(fill);

            if (makerFilled) {
                activeOrders_.erase(makerId);
            }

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
    if (!order.isValid() || !order.limitPrice) {
        throw std::invalid_argument("Invalid resting limit order");
    }

    auto [entry, inserted] = activeOrders_.try_emplace(
        order.id,
        OrderLocation{
            order.side,
            *order.limitPrice,
            {}
        }
    );

    if (!inserted) {
        throw std::invalid_argument("Duplicate active order ID");
    }

    try {
        entry->second.position = insertRestingOrder(order);
    } catch (...) {
        activeOrders_.erase(entry);
        throw;
    }
}

PriceLevel::OrderIterator OrderBook::insertRestingOrder(const Order& order) {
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
            return it->second.addIndexedOrder(order);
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
            return it->second.addIndexedOrder(order);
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

bool OrderBook::cancelOrder(OrderId id) {
    auto entry = activeOrders_.find(id);

    if (entry == activeOrders_.end()) {
        return false;
    }

    const auto& location = entry->second;

    auto cancel = [&location](auto& levels) {
        auto level = levels.find(location.price);

        if (level == levels.end()) {
            throw std::logic_error(
                "Active order index is inconsistent"
            );
        }

        level->second.eraseIndexedOrder(location.position);

        if (level->second.empty()) {
            levels.erase(level);
        }
    };

    if (location.side == Side::Buy) {
        cancel(bids_);
    } else {
        cancel(asks_);
    }

    activeOrders_.erase(entry);

    return true;
}

bool OrderBook::hasOrder(OrderId id) const {
    return activeOrders_.contains(id);
}

std::size_t OrderBook::activeOrderCount() const {
    return activeOrders_.size();
}

bool OrderBook::empty() const {
    return bids_.empty() && asks_.empty();
}

} // namespace riskbook