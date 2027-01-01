#pragma once

#include "riskbook/ExecutionResult.hpp"
#include "riskbook/PriceLevel.hpp"
#include "riskbook/PreviewFill.hpp"

#include <cstddef>
#include <functional>
#include <map>
#include <optional>
#include <unordered_map>
#include <vector>

namespace riskbook {

class OrderBook {
public:
    OrderBook() = default;

    OrderBook(const OrderBook&) = delete;
    OrderBook& operator=(const OrderBook&) = delete;

    OrderBook(OrderBook&&) = delete;
    OrderBook& operator=(OrderBook&&) = delete;

    // Returns an owned snapshot in matching order. Empty means no liquidity.
    // Any book mutation can invalidate the forecast. No shares are reserved.
    [[nodiscard]] std::vector<PreviewFill> previewMarketOrder(
        Side side, Quantity quantity
    ) const;

    [[nodiscard]] ExecutionResult submitOrder(const Order& order);
    void addLimitOrder(const Order& order);
    [[nodiscard]] bool cancelOrder(OrderId id);

    [[nodiscard]] std::optional<Price> bestBid() const;
    [[nodiscard]] std::optional<Price> bestAsk() const;
    [[nodiscard]] std::optional<Price> spread() const;

    [[nodiscard]] Quantity bidQuantityAt(Price price) const;
    [[nodiscard]] Quantity askQuantityAt(Price price) const;

    [[nodiscard]] std::size_t bidLevelCount() const;
    [[nodiscard]] std::size_t askLevelCount() const;

    [[nodiscard]] bool hasOrder(OrderId id) const;
    [[nodiscard]] std::size_t activeOrderCount() const;
    
    [[nodiscard]] bool empty() const;

private:
    [[nodiscard]] PriceLevel::OrderIterator insertRestingOrder(const Order& order);
    struct OrderLocation {
        Side side;
        Price price;
        PriceLevel::OrderIterator position;
    };
    using BidLevels = std::map<Price, PriceLevel, std::greater<Price>>;
    using AskLevels = std::map<Price, PriceLevel, std::less<Price>>;

    BidLevels bids_;
    AskLevels asks_;
    std::unordered_map<OrderId, OrderLocation> activeOrders_;
};

} // namespace riskbook