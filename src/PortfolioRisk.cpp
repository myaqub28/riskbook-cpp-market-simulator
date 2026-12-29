#include "riskbook/PortfolioRisk.hpp"

#include "riskbook/PortfolioLedger.hpp"

#include <stdexcept>

namespace riskbook {

PortfolioRisk summarizeRisk(const EquityCurve& curve) {
    const auto history = drawdownEpisodes(curve);
    std::size_t gaps = 0;
    for (const auto& episode : history.completed) {
        if (episode.hasMissingSamples) {
            ++gaps;
        }
    }
    std::optional<EquityObservation> terminal;
    if (!curve.empty()) {
        terminal.emplace(curve.at(curve.size() - 1));
    }
    return {curve.size(), curve.measurableCount(), terminal, maximumDrawdowns(curve),
            history.completed.size(), gaps, history.longestCompletedSeconds, history.open};
}

MatchedRisk summarizeRisk(const MatchedEquity& run) {
    const auto summarize = [&](const StrategyEquity& path) -> StrategyRisk {
        const auto& reference = run.immediate.curve;
        if (path.curve.empty() || path.curve.size() != reference.size()) {
            throw std::invalid_argument("Expected matching nonempty equity histories");
        }
        for (std::size_t i = 0; i < reference.size(); ++i) {
            if (path.curve.at(i).timeSeconds != reference.at(i).timeSeconds) {
                throw std::invalid_argument("Equity sampling times differ");
            }
        }
        const auto cash = reference.at(0).snapshot.initialCashCents;
        const auto expected = PortfolioLedger{cash}.applyReport(path.report);
        const auto& last = path.curve.at(path.curve.size() - 1);
        const auto& actual = last.snapshot;
        if (last.timeSeconds != path.report.endTime || actual.initialCashCents != cash ||
            actual.cashCents != expected.cashCents || actual.position != expected.position ||
            actual.markCents != expected.markCents || actual.equityCents != expected.equityCents ||
            actual.averageEntryCents != expected.averageEntryCents ||
            actual.marketValueCents != expected.marketValueCents ||
            actual.realizedPnlCents != expected.realizedPnlCents ||
            actual.unrealizedPnlCents != expected.unrealizedPnlCents ||
            actual.totalPnlCents != expected.totalPnlCents) {
            throw std::invalid_argument("Terminal observation differs from execution ledger");
        }
        return {ExecutionMetrics::calculate(path.report), summarizeRisk(path.curve)};
    };
    return {run.seed, summarize(run.immediate), summarize(run.twap), summarize(run.pov)};
}

} // namespace riskbook
