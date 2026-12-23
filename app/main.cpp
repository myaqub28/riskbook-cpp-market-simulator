#include "riskbook/OrderBook.hpp"

#include <iomanip>
#include <iostream>
#include <optional>

namespace {

void printPrice(riskbook::Price price) {
    std::cout << '$'
              << price / 100
              << '.'
              << std::setfill('0')
              << std::setw(2)
              << price % 100
              << std::setfill(' ');
}

void printSnapshot(const riskbook::OrderBook& book) {
    const auto bid = book.bestBid();
    const auto ask = book.bestAsk();
    const auto spread = book.spread();

    std::cout << "Order Book Snapshot\n";
    std::cout << "-------------------\n";

    if (bid) {
        std::cout << "Best bid: ";
        printPrice(*bid);
        std::cout << " (" << book.bidQuantityAt(*bid)
                  << " shares)\n";
    } else {
        std::cout << "Best bid: None\n";
    }

    if (ask) {
        std::cout << "Best ask: ";
        printPrice(*ask);
        std::cout << " (" << book.askQuantityAt(*ask)
                  << " shares)\n";
    } else {
        std::cout << "Best ask: None\n";
    }

    if (spread) {
        std::cout << "Spread: ";
        printPrice(*spread);
        std::cout << '\n';
    } else {
        std::cout << "Spread: N/A\n";
    }

    std::cout << "Bid levels: " << book.bidLevelCount() << '\n';
    std::cout << "Ask levels: " << book.askLevelCount() << "\n\n";
}

void printExecution(const riskbook::ExecutionResult& result) {
    std::cout << "Execution Report\n";
    std::cout << "----------------\n";

    for (const auto& trade : result.trades()) {
        std::cout << "Maker " << trade.makerOrderId
                  << " | Taker " << trade.takerOrderId
                  << " | " << trade.quantity
                  << " shares @ ";

        printPrice(trade.price);
        std::cout << '\n';
    }

    std::cout << "\nTrades: " << result.trades().size() << '\n';
    std::cout << "Executed: " << result.executedQuantity() << '\n';
    std::cout << "Resting: " << result.restingQuantity() << '\n';
    std::cout << "Canceled: " << result.canceledQuantity() << "\n\n";
}

} // namespace

int main() {
    riskbook::OrderBook book;

    book.addLimitOrder(
        riskbook::Order{1, riskbook::Side::Buy, 100, 10000}
    );

    book.addLimitOrder(
        riskbook::Order{2, riskbook::Side::Buy, 50, 10000}
    );

    book.addLimitOrder(
        riskbook::Order{3, riskbook::Side::Buy, 200, 9999}
    );

    book.addLimitOrder(
        riskbook::Order{4, riskbook::Side::Buy, 75, 9998}
    );

    book.addLimitOrder(
        riskbook::Order{5, riskbook::Side::Sell, 100, 10002}
    );

    book.addLimitOrder(
        riskbook::Order{6, riskbook::Side::Sell, 150, 10003}
    );

    book.addLimitOrder(
        riskbook::Order{7, riskbook::Side::Sell, 50, 10002}
    );

    book.addLimitOrder(
        riskbook::Order{8, riskbook::Side::Sell, 300, 10004}
    );

    std::cout << "RiskBook | Market Simulator\n\n";

    printSnapshot(book);

    const riskbook::Order incoming{
        9, riskbook::Side::Buy,
        400, std::nullopt
    };

    std::cout << "Submitting market buy order for "
              << incoming.quantity << " shares\n\n";

    const auto result = book.submitOrder(incoming);

    printExecution(result);

    printSnapshot(book);

    return 0;
}