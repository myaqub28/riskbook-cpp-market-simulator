#include "riskbook/ActiveOrderPool.hpp"

namespace riskbook {
bool ActiveOrderPool::empty() const {
    return orderIds_.empty();
}
std::size_t ActiveOrderPool::size() const {
    return orderIds_.size();
}
bool ActiveOrderPool::contains(OrderId id) const {
    return positions_.contains(id);
}
bool ActiveOrderPool::add(OrderId id) {
    if (id == 0 || contains(id)) {
        return false;
    }

    const std::size_t index = orderIds_.size();

    orderIds_.push_back(id);

    try {
        positions_.emplace(id, index);
    } catch (...) {
        orderIds_.pop_back();
        throw;
    }

    return true;
}

bool ActiveOrderPool::remove(OrderId id) {
    const auto it = positions_.find(id);

    if (it == positions_.end()) {
        return false;
    }

    const std::size_t index = it->second;
    const OrderId lastId = orderIds_.back();

    if (index != orderIds_.size() - 1) {
        orderIds_[index] = lastId;
        positions_.at(lastId) = index;
    }

    orderIds_.pop_back();
    positions_.erase(it);

    return true;
}

std::optional<OrderId> ActiveOrderPool::selectRandom(
    std::mt19937_64& engine
) const {
    if (empty()) {
        return std::nullopt;
    }

    std::uniform_int_distribution<std::size_t> distribution(
        0,
        orderIds_.size() - 1
    );

    return orderIds_[distribution(engine)];
}

} // namespace riskbook