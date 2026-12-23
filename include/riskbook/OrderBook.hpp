#pragma once

#include "riskbook/ExecutionResult.hpp"
#include "riskbook/PriceLevel.hpp"

#include <cstddef>
#include <functional>
#include <map>
#include <optional>

namespace riskbook {

class OrderBook {
public:
    [[nodiscard]] ExecutionResult submitOrder(const Order& order);
    void addLimitOrder(const Order& order);

    [[nodiscard]] std::optional<Price> bestBid() const;
    [[nodiscard]] std::optional<Price> bestAsk() const;
    [[nodiscard]] std::optional<Price> spread() const;

    [[nodiscard]] Quantity bidQuantityAt(Price price) const;
    [[nodiscard]] Quantity askQuantityAt(Price price) const;

    [[nodiscard]] std::size_t bidLevelCount() const;
    [[nodiscard]] std::size_t askLevelCount() const;

    [[nodiscard]] bool empty() const;

private:
    using BidLevels = std::map<Price, PriceLevel, std::greater<Price>>;
    using AskLevels = std::map<Price, PriceLevel, std::less<Price>>;

    BidLevels bids_;
    AskLevels asks_;
};

} // namespace riskbook