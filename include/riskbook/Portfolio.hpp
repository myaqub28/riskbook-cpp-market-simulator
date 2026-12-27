#pragma once

#include "riskbook/PortfolioSnapshot.hpp"
#include "riskbook/Types.hpp"

#include <cstdint>
#include <optional>

namespace riskbook {

class Portfolio {
public:
    explicit Portfolio(std::int64_t initialCashCents);

    [[nodiscard]] std::int64_t initialCashCents() const noexcept {
        return initialCashCents_;
    }

    [[nodiscard]] std::int64_t cashCents() const noexcept {
        return cashCents_;
    }

    [[nodiscard]] Quantity position() const noexcept {
        return position_;
    }

    // Per share. A flat account has no entry price.
    [[nodiscard]] std::optional<long double> averageEntryCents() const noexcept {
        return averageEntryCents_;
    }

    [[nodiscard]] long double realizedPnlCents() const noexcept {
        return realizedPnlCents_;
    }

    [[nodiscard]] PortfolioSnapshot snapshot(
        std::optional<long double> markCents = std::nullopt
    ) const;

    [[nodiscard]] PortfolioSnapshot snapshotFromQuotes(
        std::optional<Price> bidCents,
        std::optional<Price> askCents
    ) const;

    // Apply one owned fill. The caller is responsible for exactly-once delivery.
    void applyFill(Side side, Price priceCents, Quantity quantity);

private:
    std::int64_t initialCashCents_;
    std::int64_t cashCents_;
    Quantity position_{};
    std::optional<long double> averageEntryCents_{};
    long double realizedPnlCents_{};
};

} // namespace riskbook
