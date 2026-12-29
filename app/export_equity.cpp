#include "riskbook/PortfolioRisk.hpp"

#include <charconv>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <locale>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {
using namespace riskbook;
namespace fs = std::filesystem;

template <typename T>
T positive(std::string_view text) {
    T value{};
    const auto end = text.data() + text.size();
    const auto parsed = std::from_chars(text.data(), end, value);
    if (parsed.ec != std::errc{} || parsed.ptr != end || value <= 0) {
        throw std::invalid_argument("Expected a positive integer");
    }
    return value;
}

// Columns are numeric or fixed identifiers. An empty field denotes missing data.
template <typename T>
void field(std::ostream& out, const T& value) {
    out << ',' << value;
}

template <typename T>
void field(std::ostream& out, const std::optional<T>& value) {
    out << ',';
    if (value) {
        out << *value;
    }
}

void balances(std::ostream& out, const PortfolioSnapshot& s) {
    field(out, s.cashCents);
    field(out, s.position);
    field(out, s.averageEntryCents);
    field(out, s.markCents);
    field(out, s.marketValueCents);
    field(out, s.equityCents);
    field(out, s.realizedPnlCents);
    field(out, s.unrealizedPnlCents);
    field(out, s.totalPnlCents);
}

void maximum(std::ostream& out, const std::optional<DrawdownPoint>& point, bool relative) {
    if (!point) {
        out << ",,,";
        return;
    }
    field(out, relative ? point->relative : point->absoluteCents);
    field(out, point->peak.value().timeSeconds);
    field(out, point->timeSeconds);
}

constexpr auto balanceColumns =
    ",cash_cents,position,average_entry_cents,mark_cents,market_value_cents,equity_cents"
    ",realized_pnl_cents,unrealized_pnl_cents,total_pnl_cents";

void headers(std::ostream& risk, std::ostream& history) {
    risk << "seed,strategy,side,initial_cash_cents,requested,executed,unfilled,fill_rate"
            ",execution_cost_bps,implementation_shortfall_bps,samples,measurable,missing,coverage"
            ",terminal_seconds" << balanceColumns
         << ",max_drawdown_cents,cash_peak_seconds,cash_trough_seconds"
            ",max_drawdown_fraction,relative_peak_seconds,relative_trough_seconds"
            ",completed_episodes,completed_with_gaps,longest_completed_seconds"
            ",open_age_seconds,open_has_gaps\n";
    history << "seed,strategy,sample_index,time_seconds" << balanceColumns
            << ",peak_seconds,peak_cents,drawdown_cents,drawdown_fraction\n";
}

void writeStrategy(std::ostream& risk, std::ostream& history, std::uint64_t seed,
                   std::string_view name, const StrategyEquity& path, const StrategyRisk& summary) {
    const auto& p = summary.portfolio;
    const auto& e = summary.execution;
    const auto& last = p.terminal.value();
    risk << seed << ',' << name;
    field(risk, path.report.parent.side == Side::Buy ? "buy" : "sell");
    field(risk, last.snapshot.initialCashCents);
    field(risk, e.requestedQuantity);
    field(risk, e.executedQuantity);
    field(risk, e.unfilledQuantity);
    field(risk, e.fillRate);
    field(risk, e.executionCostBps);
    field(risk, e.implementationShortfallBps);
    field(risk, p.samples);
    field(risk, p.measurable);
    field(risk, p.missing());
    field(risk, p.coverage());
    field(risk, last.timeSeconds);
    balances(risk, last.snapshot);
    maximum(risk, p.maxima.absolute, false);
    maximum(risk, p.maxima.relative, true);
    field(risk, p.completedEpisodes);
    field(risk, p.completedWithGaps);
    field(risk, p.longestCompletedSeconds);
    if (p.openEpisode) {
        field(risk, p.openEpisode->elapsedSeconds());
        field(risk, p.openEpisode->hasMissingSamples);
    } else {
        risk << ",,";
    }
    risk << '\n';

    const auto points = calculateDrawdowns(path.curve);
    for (std::size_t i = 0; i < points.size(); ++i) {
        const auto& point = points[i];
        history << seed << ',' << name << ',' << i << ',' << point.timeSeconds;
        balances(history, path.curve.at(i).snapshot);
        if (point.peak) {
            field(history, point.peak->timeSeconds);
            field(history, point.peak->equityCents);
        } else {
            history << ",,";
        }
        field(history, point.absoluteCents);
        field(history, point.relative);
        history << '\n';
    }
}

std::ofstream output(const fs::path& file) {
    std::ofstream stream;
    stream.exceptions(std::ios::failbit | std::ios::badbit);
    stream.imbue(std::locale::classic());
    stream.open(file, std::ios::binary);
    stream << std::setprecision(std::numeric_limits<long double>::max_digits10);
    return stream;
}
} // namespace

int main(int argc, char** argv) {
    if (argc != 6) {
        std::cerr << "Usage: riskbook_equity_export NEW_DIR SEEDS INTERVALS buy|sell SHARES\n";
        return 2;
    }
    try {
        const fs::path dir{argv[1]};
        const auto seeds = positive<std::uint64_t>(argv[2]);
        const auto intervals = positive<std::size_t>(argv[3]);
        const std::string_view side{argv[4]};
        if (side != "buy" && side != "sell") {
            throw std::invalid_argument("Expected buy or sell");
        }
        StrategyExperimentConfig config{};
        config.execution.side = side == "buy" ? Side::Buy : Side::Sell;
        config.execution.parentQuantity = positive<Quantity>(argv[5]);
        if (!config.isValid()) {
            throw std::invalid_argument("Invalid strategy configuration");
        }
        constexpr std::int64_t capital = 200000000;
        if (!fs::create_directory(dir)) {
            throw std::runtime_error("Choose a new output directory");
        }
        auto risk = output(dir / "risk.csv.part");
        auto history = output(dir / "equity.csv.part");
        headers(risk, history);
        for (std::uint64_t i = 0; i < seeds; ++i) {
            const auto run = runEquityExperiment(config, i + 1, capital, intervals);
            const auto summary = summarizeRisk(run);
            writeStrategy(risk, history, run.seed, "Immediate", run.immediate, summary.immediate);
            writeStrategy(risk, history, run.seed, "TWAP", run.twap, summary.twap);
            writeStrategy(risk, history, run.seed, "POV", run.pov, summary.pov);
        }
        risk.close();
        history.close();
        fs::rename(dir / "equity.csv.part", dir / "equity.csv");
        fs::rename(dir / "risk.csv.part", dir / "risk.csv");
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Equity export failed: " << error.what() << '\n';
        return 1;
    }
}
