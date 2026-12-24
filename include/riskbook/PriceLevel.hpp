#pragma once

#include "riskbook/Order.hpp"

#include <cstddef>
#include <list>

namespace riskbook {

class PriceLevel {
public:
    PriceLevel(Price price, Side side);

    [[nodiscard]] Price price() const;
    [[nodiscard]] Side side() const;
    [[nodiscard]] Quantity totalQuantity() const;
    [[nodiscard]] std::size_t orderCount() const;
    [[nodiscard]] bool empty() const;

    [[nodiscard]] const Order& front() const;

    void addOrder(const Order& order);
    void removeFront();
    void fillFront(Quantity quantity);

    [[nodiscard]] bool cancelOrder(OrderId id);

private:
    Price price_;
    Side side_;
    Quantity totalQuantity_{};
    std::list<Order> orders_;
};

} // namespace riskbook