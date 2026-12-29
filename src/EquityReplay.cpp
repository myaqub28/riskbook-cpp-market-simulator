#include "riskbook/EquityReplay.hpp"

#include "riskbook/MarketSimulator.hpp"
#include "riskbook/PortfolioLedger.hpp"

#include <cmath>
#include <stdexcept>

namespace riskbook {

EquityCurve replayEquity(const SimulationConfig& market, const ExecutionReport& report,
                         std::int64_t initialCashCents, std::size_t intervals) {
    if (intervals == 0) {
        throw std::invalid_argument("Equity replay requires a positive interval count");
    }
    PortfolioLedger ledger{initialCashCents};
    const auto terminal = ledger.applyReport(report);
    MarketSimulator simulator{market};
    Portfolio account{initialCashCents};
    EquityCurve curve;
    if (report.startTime > 0) {
        curve.append({0, account.snapshot()});
    }
    simulator.advanceTo(report.startTime);
    const auto& book = simulator.orderBook();
    if (book.bestBid() != report.arrivalBid || book.bestAsk() != report.arrivalAsk) {
        throw std::logic_error("Replay arrival quotes differ from report");
    }
    const auto startVolume = simulator.stats().tradedVolume;
    auto next = report.executions.begin();
    for (std::size_t i = 0; ; ++i) {
        const double time = std::lerp(report.startTime, report.endTime,
            static_cast<double>(i) / static_cast<double>(intervals));
        if ((i > 0 && time <= curve.at(curve.size() - 1).timeSeconds) ||
            (i < intervals && time >= report.endTime)) {
            throw std::invalid_argument("Equity grid timestamps are indistinguishable");
        }
        while (next != report.executions.end() && next->submissionTime <= time) {
            simulator.advanceTo(next->submissionTime);
            const auto actual = simulator.submitStrategyOrder(next->scheduledOrder);
            if (actual.result.order().id != next->result.order().id ||
                actual.result.trades() != next->result.trades() ||
                actual.unfilledQuantity() != next->unfilledQuantity()) {
                throw std::logic_error("Replay child execution differs from report");
            }
            for (const auto& trade : actual.result.trades()) {
                account.applyFill(trade.takerSide, trade.price, trade.quantity);
            }
            ++next;
        }
        simulator.advanceTo(time);
        curve.append({time, account.snapshotFromQuotes(book.bestBid(), book.bestAsk())});
        if (i == intervals) {
            break;
        }
    }
    const auto& last = curve.at(curve.size() - 1).snapshot;
    if (next != report.executions.end() || book.bestBid() != report.terminalBid ||
        book.bestAsk() != report.terminalAsk ||
        simulator.stats().tradedVolume - startVolume != report.externalTradedVolume ||
        last.cashCents != terminal.cashCents || last.position != terminal.position ||
        last.equityCents != terminal.equityCents) {
        throw std::logic_error("Replay terminal state differs from report");
    }
    return curve;
}

} // namespace riskbook
