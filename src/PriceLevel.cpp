#include "riskbook/PriceLevel.hpp"

#include <limits>
#include <stdexcept>
#include <algorithm>

namespace riskbook {

PriceLevel::PriceLevel(Price price, Side side)
    : price_(price), side_(side) {
    if (price <= 0) {
        throw std::invalid_argument("Price level must have a positive price");
    }
}

Price PriceLevel::price() const {
    return price_;
}

Side PriceLevel::side() const {
    return side_;
}

Quantity PriceLevel::totalQuantity() const {
    return totalQuantity_;
}

std::size_t PriceLevel::orderCount() const {
    return orders_.size();
}

bool PriceLevel::empty() const {
    return orders_.empty();
}

const Order& PriceLevel::front() const {
    if (empty()) {
        throw std::out_of_range("Cannot access an empty price level");
    }

    return orders_.front();
}

void PriceLevel::addOrder(const Order& order) {
    static_cast<void>(addIndexedOrder(order));
}

PriceLevel::OrderIterator PriceLevel::addIndexedOrder(
    const Order& order
) {
    if (!order.isValid()) {
        throw std::invalid_argument("Invalid order");
    }

    if (!order.limitPrice) {
        throw std::invalid_argument("Market orders cannot rest at a price level");
    }

    if (*order.limitPrice != price_) {
        throw std::invalid_argument("Order price does not match price level");
    }

    if (order.side != side_) {
        throw std::invalid_argument("Order side does not match price level");
    }

    if (order.quantity >
        std::numeric_limits<Quantity>::max() - totalQuantity_) {
        throw std::overflow_error("Price level quantity overflow");
    }

    const auto position = orders_.insert(
        orders_.end(),
        order
    );

    totalQuantity_ += order.quantity;

    return position;
}

void PriceLevel::removeFront() {
    if (empty()) {
        throw std::out_of_range("Cannot remove from an empty price level");
    }

    totalQuantity_ -= orders_.front().quantity;
    orders_.pop_front();
}

void PriceLevel::fillFront(Quantity quantity) {
    if (empty()) {
        throw std::out_of_range("Cannot fill an empty price level");
    }

    Order& order = orders_.front();

    if (quantity <= 0 || quantity > order.quantity) {
        throw std::invalid_argument("Invalid fill quantity");
    }

    if (quantity == order.quantity) {
        removeFront();
        return;
    }

    order.quantity -= quantity;
    totalQuantity_ -= quantity;
}
void PriceLevel::eraseIndexedOrder(OrderIterator position) {
    totalQuantity_ -= position->quantity;

    orders_.erase(position);
}
bool PriceLevel::cancelOrder(OrderId id) {
    auto it = std::find_if(
        orders_.begin(),
        orders_.end(),
        [id](const Order& order) {
            return order.id == id;
        }
    );
    if (it == orders_.end()) {
        return false;
    }
    eraseIndexedOrder(it);
    return true;
}
} // namespace riskbook