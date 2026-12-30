#include "riskbook/RiskExperiment.hpp"

#include "riskbook/PortfolioLedger.hpp"
#include "riskbook/PovExecutor.hpp"
#include "riskbook/TwapExecutor.hpp"

#include <stdexcept>
#include <utility>

namespace riskbook {

RiskExperiment::RiskExperiment(const RiskExperimentConfig& config)
    : config_(config) {
    if (!config_.isValid()) {
        throw std::invalid_argument("Invalid risk experiment configuration");
    }
}

RiskExperimentResult RiskExperiment::run(std::uint64_t seed) const {
    const auto& strategy = config_.strategy;
    const auto& execution = strategy.execution;
    auto market = execution.market;
    market.seed = seed;
    const ParentOrder parent{1, execution.side, execution.parentQuantity};
    const PreTradeRiskManager manager{config_.limits};
    using Quotes = std::pair<std::optional<Price>, std::optional<Price>>;
    std::optional<Quotes> arrival;

    auto observe = [&](const auto& executor) -> RiskObservation {
        MarketSimulator simulator{market};
        PortfolioLedger ledger{config_.openingCashCents};
        const auto result = executor.executeWithRisk(
            simulator, parent, execution.warmupSeconds, ledger.portfolio(), manager);
        auto summary = summarizeRiskExecution(parent, result);
        if (!result.report) {
            return {std::move(summary), std::nullopt, 0};
        }

        const auto& report = *result.report;
        const Quotes quotes{report.arrivalBid, report.arrivalAsk};
        if (arrival && *arrival != quotes) {
            throw std::logic_error("Risk experiment arrival quotes differ");
        }
        arrival = quotes;

        const auto metrics = ExecutionMetrics::calculate(report);
        const auto replay = ledger.applyReport(report);
        const auto& terminal = summary.terminal.value();
        if (metrics.executedQuantity != summary.executedQuantity ||
            metrics.unfilledQuantity != summary.remainingQuantity ||
            replay.position != terminal.position ||
            replay.cashCents != terminal.cashCents ||
            replay.averageEntryCents != terminal.averageEntryCents ||
            replay.realizedPnlCents != terminal.realizedPnlCents ||
            replay.unrealizedPnlCents != terminal.unrealizedPnlCents ||
            replay.equityCents != terminal.equityCents ||
            replay.totalPnlCents != terminal.totalPnlCents) {
            throw std::logic_error("Risk experiment reconciliation failed");
        }
        // Each account starts flat and trades one side without fees.
        // The execution session checks cumulative notional before each fill.
        const auto notional = parent.side == Side::Buy
            ? config_.openingCashCents - replay.cashCents
            : replay.cashCents - config_.openingCashCents;
        return {std::move(summary), metrics, notional};
    };

    const auto seconds = execution.executionSeconds;
    return {seed,
            observe(TwapExecutor{TwapStrategy{seconds, 1}}),
            observe(TwapExecutor{TwapStrategy{seconds, execution.twapSlices}}),
            observe(PovExecutor{PovStrategy{strategy.participationBps},
                                seconds, strategy.povObservations})};
}

} // namespace riskbook
