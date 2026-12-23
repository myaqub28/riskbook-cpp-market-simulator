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
- Sorted bid and ask price levels using STL maps
- Resting limit order insertion
- Best bid, best ask, and bid-ask spread calculation
- Aggregate market depth queries at individual price levels
- Order book snapshot demonstration
- Partial and complete fills at individual price levels
- FIFO priority preservation during partial execution
- Trade records with maker and taker order identifiers
- Execution result accounting for filled, resting, and canceled quantities
- Execution price and quantity validation
- Price-time-priority matching engine
- Market and limit order execution
- Multi-level matching and partial fills
- Maker-price execution and transaction generation
- Automatic removal of exhausted price levels
- Cancellation of unfilled market order quantities

### Planned

- Simulated market event generation
- TWAP and participation-of-volume execution strategies
- Implementation shortfall analysis
- Mark-to-market profit and loss
- Value at Risk and Expected Shortfall
- Continuous integration with GitHub Actions
- Performance benchmarks and statistical analysis
- Active order indexing and cancellation by order ID
- Duplicate active order ID prevention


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

The automated test suite covers order validation, FIFO priority,
aggregate quantity accounting, partial and complete fills, price-level
validation, price sorting, spread calculation, market depth, crossing
order rejection, exception handling, and integer overflow protection.

## Example Output

```text
RiskBook | Market Simulator

Order Book Snapshot
-------------------
Best bid: $100.00 (150 shares)
Best ask: $100.02 (150 shares)
Spread: $0.02
Bid levels: 3
Ask levels: 3

Submitting market buy order for 400 shares

Execution Report
----------------
Maker 5 | Taker 9 | 100 shares @ $100.02
Maker 7 | Taker 9 | 50 shares @ $100.02
Maker 6 | Taker 9 | 150 shares @ $100.03
Maker 8 | Taker 9 | 100 shares @ $100.04

Trades: 4
Executed: 400
Resting: 0
Canceled: 0

Order Book Snapshot
-------------------
Best bid: $100.00 (150 shares)
Best ask: $100.04 (200 shares)
Spread: $0.04
Bid levels: 3
Ask levels: 1
```

## Design Decisions

Prices are represented as signed 64-bit integers using a one-cent
tick size to avoid floating-point precision errors during price comparisons.

Orders use an optional limit price to distinguish market orders from
limit orders. An absent limit price represents a market order.

Each price level maintains a doubly linked list of resting orders in
arrival order. This preserves FIFO priority and supports constant-time
insertion at the back and removal from the front. Aggregate quantity is
maintained incrementally to allow constant-time volume queries.

Bid and ask price levels are stored in separate ordered maps. Bids are
sorted in descending order and asks in ascending order, enabling
constant-time retrieval of the best available prices.

Price-level insertion and lookup have logarithmic complexity in the
number of active price levels. Orders sharing a price level retain
their arrival order through a FIFO queue.
Individual executions are represented as trade records containing the
maker and taker order identifiers, execution price, quantity, and incoming
order side.

Execution results maintain an ordered collection of trades and track
cumulative executed quantity. Remaining quantities are derived from the
original order to preserve accounting consistency and prevent overfills.

The matching engine processes incoming orders against the best available
opposing price and preserves FIFO priority within each price level.
Transactions execute at the resting order's price.

Market orders consume available liquidity and cancel any unfilled
remainder. Limit orders execute within their specified price constraints
and place eligible remaining quantities into the resting book.

## Scope

RiskBook is an educational simulation of market mechanics. It does not
connect to live exchanges or execute real financial transactions.