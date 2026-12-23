#pragma once

#include "riskbook/Order.hpp"
#include "riskbook/Trade.hpp"

#include <stdexcept>
#include <vector>

namespace riskbook {

class ExecutionResult {
public:
    explicit ExecutionResult(const Order& order)
        : order_(order) {
        if (!order_.isValid()) {
            throw std::invalid_argument("Invalid incoming order");
        }
    }

    [[nodiscard]] const Order& order() const {
        return order_;
    }

    [[nodiscard]] const std::vector<Trade>& trades() const {
        return trades_;
    }

    [[nodiscard]] Quantity executedQuantity() const {
        return executedQuantity_;
    }

    [[nodiscard]] Quantity remainingQuantity() const {
        return order_.quantity - executedQuantity_;
    }

    [[nodiscard]] bool fullyFilled() const {
        return remainingQuantity() == 0;
    }

    [[nodiscard]] Quantity restingQuantity() const {
        return order_.limitPrice ? remainingQuantity() : 0;
    }

    [[nodiscard]] Quantity canceledQuantity() const {
        return order_.limitPrice ? 0 : remainingQuantity();
    }

    void recordTrade(const Trade& trade) {
        if (trade.makerOrderId == 0 ||
            trade.makerOrderId == trade.takerOrderId ||
            trade.takerOrderId != order_.id ||
            trade.takerSide != order_.side) {
            throw std::invalid_argument("Invalid trade identity");
        }

        if (trade.price <= 0 ||
            trade.quantity <= 0 ||
            trade.quantity > remainingQuantity()) {
            throw std::invalid_argument("Invalid trade price or quantity");
        }

        if (order_.limitPrice) {
            const Price limit = *order_.limitPrice;

            if ((order_.side == Side::Buy && trade.price > limit) ||
                (order_.side == Side::Sell && trade.price < limit)) {
                throw std::invalid_argument("Trade violates limit price");
            }
        }

        trades_.push_back(trade);
        executedQuantity_ += trade.quantity;
    }

private:
    Order order_;
    std::vector<Trade> trades_;
    Quantity executedQuantity_{};
};

} // namespace riskbook