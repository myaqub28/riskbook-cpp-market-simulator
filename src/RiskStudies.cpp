#include "riskbook/RiskStudies.hpp"

#include <utility>

namespace riskbook {

std::vector<RiskSetting> riskStudySettings() {
    std::vector<RiskSetting> rows;
    const RiskExperimentConfig baseline{};
    auto add = [&](const char* study, std::string name, const RiskExperimentConfig& config) {
        rows.push_back({study, std::move(name), config});
    };

    // The first four TWAP slices contain 834 shares, the rest 833.
    add("child-quantity", "unrestricted", baseline);
    for (const auto shares : {0, 833, 834, 1000, 1250, 1350, 1500, 9999, 10000}) {
        auto config = baseline;
        config.limits.maxChildQuantity = shares;
        add("child-quantity", "shares-" + std::to_string(shares), config);
    }

    // Dollar settings bracket reference values. Actual sweeps may cost more.
    add("child-notional", "unrestricted", baseline);
    for (const auto dollars : {0, 83300, 83400, 83500, 125000, 135000, 150000,
                               1000000, 1001000}) {
        auto config = baseline;
        config.limits.maxChildNotionalCents = dollars * 100LL;
        add("child-notional", "usd-" + std::to_string(dollars), config);
    }

    add("cash", "unrestricted", baseline);
    for (const auto dollars : {0, 250000, 500000, 750000, 999000, 1000000,
                               1000500, 1001000, 2000000}) {
        auto config = baseline;
        config.openingCashCents = dollars * 100LL;
        config.limits.enforceCashBuyingPower = true;
        add("cash", "usd-" + std::to_string(dollars), config);
    }

    add("exposure", "unrestricted", baseline);
    for (const auto shares : {7500, 9999, 10000, 10001}) {
        auto config = baseline;
        config.limits.maxLongPosition = shares;
        add("exposure", "long-" + std::to_string(shares), config);
    }
    // One cent per share changes the 10,000-share exposure by 100 USD.
    for (const auto dollars : {999000, 999900, 1000000, 1000100, 1001000}) {
        auto config = baseline;
        config.limits.maxGrossExposureCents = dollars * 100LL;
        add("exposure", "gross-usd-" + std::to_string(dollars), config);
    }

    // Full factorial. Hold opening cash fixed even with enforcement off.
    for (int quantity : {0, 1}) {
        for (int cash : {0, 1}) {
            for (int gross : {0, 1}) {
                auto config = baseline;
                config.openingCashCents = 75000000;
                if (quantity) config.limits.maxChildQuantity = 1350;
                config.limits.enforceCashBuyingPower = cash != 0;
                if (gross) config.limits.maxGrossExposureCents = 100000000;
                add("combined", "q" + std::to_string(quantity) +
                    "-c" + std::to_string(cash) + "-g" + std::to_string(gross), config);
            }
        }
    }
    return rows;
}

} // namespace riskbook
