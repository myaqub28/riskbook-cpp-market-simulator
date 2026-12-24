#pragma once

#include "riskbook/Types.hpp"

#include <cstddef>
#include <optional>
#include <random>
#include <unordered_map>
#include <vector>

namespace riskbook {

class ActiveOrderPool {
public:
    [[nodiscard]] bool empty() const;

    [[nodiscard]] std::size_t size() const;

    [[nodiscard]] bool contains(OrderId id) const;

    bool add(OrderId id);

    bool remove(OrderId id);

    [[nodiscard]] std::optional<OrderId> selectRandom(
        std::mt19937_64& engine
    ) const;

private:
    std::vector<OrderId> orderIds_;

    std::unordered_map<OrderId, std::size_t> positions_;
};

} // namespace riskbook