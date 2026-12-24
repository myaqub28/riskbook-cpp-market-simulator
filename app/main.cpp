#include "riskbook/MarketSimulator.hpp"
#include "riskbook/SimulationConfig.hpp"

#include <charconv>
#include <chrono>
#include <cstdint>
#include <exception>
#include <iomanip>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <system_error>

namespace {
std::uint64_t parseUnsigned(std::string_view text) {
    std::uint64_t value{};

    const auto result = std::from_chars(
        text.data(),
        text.data() + text.size(),
        value
    );

    if (result.ec != std::errc{} ||
        result.ptr != text.data() + text.size()) {
        throw std::invalid_argument(
            "Expected a non-negative integer"
        );
    }

    return value;
}

void printPrice(
    std::string_view label,
    std::optional<riskbook::Price> price
) {
    std::cout << label;

    if (!price.has_value()) {
        std::cout << "N/A\n";
        return;
    }

    std::cout << '$'
              << *price / 100
              << '.'
              << std::setfill('0')
              << std::setw(2)
              << *price % 100
              << std::setfill(' ')
              << '\n';
}

void verifySimulation(
    const riskbook::MarketSimulator& simulator,
    riskbook::SequenceNumber expectedEvents
) {
    const auto& stats = simulator.stats();
    const auto& book = simulator.orderBook();

    if (simulator.eventCount() != expectedEvents ||
        stats.totalEvents() != expectedEvents) {
        throw std::logic_error("Event accounting mismatch");
    }

    if (stats.cancellationAttempts !=
        stats.successfulCancellations +
        stats.unsuccessfulCancellations) {
        throw std::logic_error(
            "Cancellation accounting mismatch"
        );
    }

    if (stats.tradedVolume < 0 ||
        stats.tradedVolume > stats.submittedVolume / 2) {
        throw std::logic_error(
            "Invalid traded volume"
        );
    }

    if (stats.unfilledMarketVolume < 0 ||
        stats.unfilledMarketVolume >
            stats.submittedVolume - 2 * stats.tradedVolume) {
        throw std::logic_error(
            "Invalid unfilled market volume"
        );
    }

    if (simulator.activeOrderCount() !=
        book.activeOrderCount()) {
        throw std::logic_error(
            "Active order count mismatch"
        );
    }

    const auto bid = book.bestBid();
    const auto ask = book.bestAsk();

    if (bid && ask && *bid >= *ask) {
        throw std::logic_error(
            "Crossed or locked order book"
        );
    }
}

void printReport(
    const riskbook::MarketSimulator& simulator,
    const riskbook::SimulationConfig& config,
    double runtimeSeconds
) {
    const auto& stats = simulator.stats();
    const auto& book = simulator.orderBook();

    std::cout << std::fixed << std::setprecision(6);

    std::cout << "\n========================================\n";
    std::cout << "       RiskBook Market Simulator\n";
    std::cout << "========================================\n";

    std::cout << "\nSIMULATION CONFIGURATION\n";
    std::cout << "----------------------------------------\n";

    std::cout << "Random seed: " << config.seed << '\n';

    std::cout << "Events processed: "
              << simulator.eventCount() << '\n';

    std::cout << "Simulated duration (s): "
              << simulator.currentTime() << '\n';

    std::cout << "Arrival rate: "
              << config.arrivalRate << '\n';

    printPrice("Reference price: ", config.referencePrice);

    std::cout << "\nORDER FLOW\n";
    std::cout << "----------------------------------------\n";

    std::cout << "Limit orders: "
              << stats.limitOrders << '\n';

    std::cout << "Market orders: "
              << stats.marketOrders << '\n';

    std::cout << "Total orders: "
              << stats.totalOrders() << '\n';

    std::cout << "Cancellation attempts: "
              << stats.cancellationAttempts << '\n';

    std::cout << "Successful cancellations: "
              << stats.successfulCancellations << '\n';

    std::cout << "Unsuccessful cancellations: "
              << stats.unsuccessfulCancellations << '\n';

    std::cout << "\nEXECUTION STATISTICS\n";
    std::cout << "----------------------------------------\n";

    std::cout << "Executed trades: "
              << stats.trades << '\n';

    std::cout << "Submitted volume: "
              << stats.submittedVolume << '\n';

    std::cout << "Traded volume: "
              << stats.tradedVolume << '\n';

    std::cout << "Unfilled market volume: "
              << stats.unfilledMarketVolume << '\n';

    std::cout << "\nFINAL ORDER BOOK\n";
    std::cout << "----------------------------------------\n";

    std::cout << "Active orders: "
              << simulator.activeOrderCount() << '\n';

    printPrice("Best bid: ", book.bestBid());
    printPrice("Best ask: ", book.bestAsk());

    const auto spread = book.spread();

    if (spread.has_value()) {
        std::cout << "Spread (cents): "
                  << *spread << '\n';
    } else {
        std::cout << "Spread (cents): N/A\n";
    }

    std::cout << "\nCOMPUTATIONAL PERFORMANCE\n";
    std::cout << "----------------------------------------\n";

    std::cout << "Runtime (s): "
              << runtimeSeconds << '\n';

    if (runtimeSeconds > 0.0) {
        const double throughput =
            static_cast<double>(simulator.eventCount()) /
            runtimeSeconds;

        std::cout << std::setprecision(2);

        std::cout << "Events per second: "
                  << throughput << '\n';
    } else {
        std::cout << "Events per second: N/A\n";
    }

    std::cout << "\nAccounting checks: PASSED\n";

    std::cout << "========================================\n\n";
}

} // namespace

int main(int argc, char* argv[]) {
    try {
        if (argc > 3) {
            std::cerr << "Usage: riskbook [events] [seed]\n";
            return 1;
        }

        riskbook::SimulationConfig config;

        riskbook::SequenceNumber events = 100000;

        if (argc >= 2) {
            events = parseUnsigned(argv[1]);
        }

        if (argc >= 3) {
            config.seed = parseUnsigned(argv[2]);
        }

        riskbook::MarketSimulator simulator{config};

        const auto start =
            std::chrono::steady_clock::now();

        simulator.run(events);

        const auto finish =
            std::chrono::steady_clock::now();

        const std::chrono::duration<double> elapsed =
            finish - start;

        verifySimulation(simulator, events);

        printReport(simulator, config, elapsed.count());

        return 0;
    } catch (const std::exception& error) {
        std::cerr << "RiskBook error: "
                  << error.what() << '\n';

        return 1;
    }
}
