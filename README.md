# RiskBook

RiskBook is a C++20 market microstructure simulator designed to explore
order matching, algorithmic execution, transaction costs, and portfolio risk.

The project models a single-asset market using integer-based price ticks
and discrete share quantities.

## Development Status

RiskBook is under active development.

### Implemented

- C++20 project configuration with CMake
- Market and limit order representation
- Integer-based price representation
- Order ID, quantity, and limit price validation

### Planned

- Price-time-priority limit order book
- Order matching, cancellation, and partial fills
- Simulated market event generation
- TWAP and participation-of-volume execution strategies
- Implementation shortfall analysis
- Mark-to-market profit and loss
- Value at Risk and Expected Shortfall
- Automated testing and continuous integration
- Performance benchmarks and statistical analysis

## Requirements

- C++20-compatible compiler
- CMake 3.20 or newer
- Ninja

## Build and Run

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build
./build/riskbook
```

## Design Decisions

Prices are represented as signed 64-bit integers using a one-cent
tick size to avoid floating-point precision errors during price comparisons.

Orders use an optional limit price to distinguish market orders from
limit orders. An absent limit price represents a market order.

## Scope

RiskBook is an educational simulation of market mechanics. It does not
connect to live exchanges or execute real financial transactions.