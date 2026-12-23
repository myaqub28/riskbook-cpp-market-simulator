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
- Automated unit testing with GoogleTest and CTest
- FIFO price levels for resting limit orders
- Constant-time aggregate quantity tracking
- Price-level validation and integer overflow protection

### Planned

- Price-time-priority limit order book
- Order matching, cancellation, and partial fills
- Simulated market event generation
- TWAP and participation-of-volume execution strategies
- Implementation shortfall analysis
- Mark-to-market profit and loss
- Value at Risk and Expected Shortfall
- Continuous integration with GitHub Actions
- Performance benchmarks and statistical analysis

## Requirements

- C++20-compatible compiler
- CMake 3.20 or newer
- Ninja
- GoogleTest (libgtest-dev on Ubuntu)

## Build and Run

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build
./build/riskbook
```

## Running Tests

```bash
ctest --test-dir build --output-on-failure
```

The test suite covers order validation, FIFO priority, aggregate quantity
accounting, invalid price levels, exception handling, and integer overflow
protection.

## Design Decisions

Prices are represented as signed 64-bit integers using a one-cent
tick size to avoid floating-point precision errors during price comparisons.

Orders use an optional limit price to distinguish market orders from
limit orders. An absent limit price represents a market order.

Each price level maintains a doubly linked list of resting orders in
arrival order. This preserves FIFO priority and supports constant-time
insertion at the back and removal from the front. Aggregate quantity is
maintained incrementally to allow constant-time volume queries.

## Scope

RiskBook is an educational simulation of market mechanics. It does not
connect to live exchanges or execute real financial transactions.