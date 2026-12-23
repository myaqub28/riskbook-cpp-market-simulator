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

    const auto bid = book.bestBid();
    const auto ask = book.bestAsk();
    const auto spread = book.spread();

    std::cout << "RiskBook | Market Simulator\n\n";
    std::cout << "Order Book Snapshot\n";
    std::cout << "-------------------\n";

    if (bid) {
        std::cout << "Best bid: ";
        printPrice(*bid);
        std::cout << " (" << book.bidQuantityAt(*bid)
                  << " shares)\n";
    }

    if (ask) {
        std::cout << "Best ask: ";
        printPrice(*ask);
        std::cout << " (" << book.askQuantityAt(*ask)
                  << " shares)\n";
    }

    if (spread) {
        std::cout << "Spread: ";
        printPrice(*spread);
        std::cout << '\n';
    }

    std::cout << "Bid levels: " << book.bidLevelCount() << '\n';
    std::cout << "Ask levels: " << book.askLevelCount() << '\n';

    return 0;
}