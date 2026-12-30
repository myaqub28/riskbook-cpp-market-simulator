#pragma once

#include "riskbook/RiskExperiment.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace riskbook {

inline constexpr std::uint64_t riskFirstSeed = 1;
inline constexpr std::uint64_t riskLastSeed = 100;

struct RiskSetting {
    std::string study;
    std::string setting;
    RiskExperimentConfig config;
};

// The pair (study, setting) identifies a row of the design. Controls
// deliberately recur across studies and are not independent replicates.
[[nodiscard]] std::vector<RiskSetting> riskStudySettings();

} // namespace riskbook
