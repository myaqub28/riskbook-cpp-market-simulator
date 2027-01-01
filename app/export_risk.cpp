#include "riskbook/RiskStudies.hpp"

#include <iomanip>
#include <iostream>
#include <limits>
#include <locale>
#include <stdexcept>
#include <string_view>

namespace {
using namespace riskbook;

const char* outcomeName(RiskOutcome outcome) {
    switch (outcome) {
        case RiskOutcome::Completed: return "completed";
        case RiskOutcome::Incomplete: return "incomplete";
        case RiskOutcome::ParentRejected: return "parent_rejected";
        case RiskOutcome::ChildRejected: return "child_rejected";
    }
    throw std::logic_error("Unknown risk outcome");
}

const char* reasonName(RiskRejectionReason reason) {
    using R = RiskRejectionReason;
    switch (reason) {
        case R::InvalidRequest: return "InvalidRequest";
        case R::ArithmeticOverflow: return "ArithmeticOverflow";
        case R::ParentQuantityExceeded: return "ParentQuantityExceeded";
        case R::ChildQuantityExceeded: return "ChildQuantityExceeded";
        case R::ShortSellingDisabled: return "ShortSellingDisabled";
        case R::LongPositionExceeded: return "LongPositionExceeded";
        case R::ShortPositionExceeded: return "ShortPositionExceeded";
        case R::MissingRiskPrice: return "MissingRiskPrice";
        case R::InvalidRiskPrice: return "InvalidRiskPrice";
        case R::PreviewUnavailable: return "PreviewUnavailable";
        case R::ParentNotionalExceeded: return "ParentNotionalExceeded";
        case R::ChildNotionalExceeded: return "ChildNotionalExceeded";
        case R::GrossExposureExceeded: return "GrossExposureExceeded";
        case R::InsufficientCash: return "InsufficientCash";
    }
    throw std::logic_error("Unknown rejection reason");
}

// Labels are controlled identifiers. Missing numeric values are empty fields.
template<class T>
void writeValue(const T& value) {
    std::cout << value;
}

template<class T>
void writeValue(const std::optional<T>& value) {
    if (value) writeValue(*value);
}

template<class... Fields>
void append(const Fields&... fields) {
    ((std::cout << ',', writeValue(fields)), ...);
}

void writeRow(const RiskSetting& setting, std::uint64_t seed,
              const char* strategy, const RiskObservation& observation) {
    const auto& config = setting.config;
    const auto& e = config.strategy.execution;
    const auto& limits = config.limits;
    const auto& s = observation.summary;
    std::cout << setting.study;
    append(setting.setting, seed, strategy, e.side == Side::Buy ? "buy" : "sell",
           e.parentQuantity, e.market.referencePrice, e.market.arrivalRate,
           e.warmupSeconds, e.executionSeconds, e.twapSlices,
           config.strategy.participationBps, config.strategy.povObservations,
           config.openingCashCents, limits.maxChildQuantity,
           limits.maxChildNotionalCents, limits.enforceCashBuyingPower,
           limits.maxLongPosition, limits.maxGrossExposureCents,
           outcomeName(s.outcome), s.submittedChildren, s.executedQuantity,
           s.remainingQuantity, s.fillRate, observation.executedNotionalCents);
    if (s.rejection) {
        const auto detail = s.rejection->rejection().value();
        append(reasonName(detail.reason), s.rejection->childAttempt(),
               detail.measured, detail.allowed);
    } else {
        append("", "", "", "");
    }
    if (observation.metrics) {
        const auto& m = *observation.metrics;
        append(m.tradeCount, m.externalTradedVolume, m.realizedParticipationRate,
               m.averageExecutionPrice, m.arrivalMidpoint, m.terminalMidpoint,
               m.executionCostDollars, m.executionCostBps, m.opportunityCostDollars,
               m.opportunityCostBps, m.implementationShortfallDollars,
               m.implementationShortfallBps);
    } else {
        append("", "", "", "", "", "", "", "", "", "", "", "");
    }
    if (s.terminal) {
        const auto& t = *s.terminal;
        append(t.cashCents, t.position, t.averageEntryCents, t.markCents,
               t.marketValueCents, t.equityCents, t.realizedPnlCents,
               t.unrealizedPnlCents, t.totalPnlCents);
    } else {
        append("", "", "", "", "", "", "", "", "");
    }
    std::cout << '\n';
}
} // namespace

int main(int argc, char** argv) {
    using namespace riskbook;
    const bool smoke = argc == 2 && std::string_view{argv[1]} == "--smoke";
    if (!smoke && (argc != 2 || std::string_view{argv[1]} != "--all")) {
        std::cerr << "Usage: riskbook_risk_export --smoke|--all > output.csv\n";
        return 2;
    }
    try {
        std::cout.exceptions(std::ios::badbit | std::ios::failbit);
        std::cout.imbue(std::locale::classic());
        std::cout << std::setprecision(std::numeric_limits<long double>::max_digits10)
            << "study,setting,seed,strategy,side,parent_quantity,reference_price_cents,"
               "arrival_rate,warmup_seconds,execution_seconds,twap_slices,participation_bps,"
               "pov_observations,opening_cash_cents,max_child_quantity,max_child_notional_cents,"
               "enforce_cash,max_long_position,max_gross_exposure_cents,outcome,submitted_children,"
               "executed_quantity,remaining_quantity,fill_rate,executed_notional_cents,"
               "rejection_reason,rejected_attempt,rejection_measured,rejection_allowed,"
               "trade_count,external_volume,participation_rate,average_execution_price_usd,"
               "arrival_midpoint_usd,terminal_midpoint_usd,execution_cost_usd,execution_cost_bps,"
               "opportunity_cost_usd,opportunity_cost_bps,shortfall_usd,shortfall_bps,"
               "cash_cents,position,average_entry_cents,mark_cents,market_value_cents,"
               "equity_cents,realized_pnl_cents,unrealized_pnl_cents,total_pnl_cents\n";
        const auto last = smoke ? riskFirstSeed : riskLastSeed;
        for (const auto& setting : riskStudySettings()) {
            const RiskExperiment experiment{setting.config};
            for (auto seed = riskFirstSeed; seed <= last; ++seed) {
                const auto run = experiment.run(seed);
                writeRow(setting, seed, "Immediate", run.immediate);
                writeRow(setting, seed, "TWAP", run.twap);
                writeRow(setting, seed, "POV", run.pov);
            }
        }
        std::cout.flush();
    } catch (const std::exception& error) {
        std::cerr << "Risk export failed: " << error.what() << '\n';
        return 1;
    }
}
