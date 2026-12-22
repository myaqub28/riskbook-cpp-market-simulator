#include "riskbook/Order.hpp"

#include <iostream>
#include <optional>

int main() {
    std::cout << "RiskBook | Market simulator\n";

    const riskbook::Order buyOrder{
        1,
        riskbook::Side::Buy,
        60,
        10002
    };

    const riskbook::Order sellOrder{
        2,
        riskbook::Side::Sell,
        40,
        std::nullopt
    };

    const riskbook::Order invalidOrder{
        3,
        riskbook::Side::Buy,
        0,
        10002
    };

    std::cout << std::boolalpha;

    std::cout << "Buy limit order valid: "
              << buyOrder.isValid() << '\n';

    std::cout << "Sell market order valid: "
              << sellOrder.isValid() << '\n';

    std::cout << "Zero quantity order valid: "
              << invalidOrder.isValid() << '\n';

    return 0;
}