#include "riskbook/EquityExperiment.hpp"

#include "riskbook/EquityReplay.hpp"

#include <stdexcept>
#include <utility>

namespace riskbook {

MatchedEquity runEquityExperiment(const StrategyExperimentConfig& config,
                                  std::uint64_t seed, std::int64_t initialCashCents,
                                  std::size_t intervals) {
    if (initialCashCents < 0 || intervals == 0) {
        throw std::invalid_argument("Expected nonnegative opening cash and positive intervals");
    }
    auto market = config.execution.market;
    market.seed = seed;
    auto reports = StrategyExperiment{config}.runReports(seed);
    const auto sample = [&](ExecutionReport& report) {
        auto curve = replayEquity(market, report, initialCashCents, intervals);
        return StrategyEquity{std::move(report), std::move(curve)};
    };
    return {seed, sample(reports.immediate), sample(reports.twap), sample(reports.pov)};
}

} // namespace riskbook
