# RiskBook

[![RiskBook CI](https://github.com/myaqub28/riskbook-cpp-market-simulator/actions/workflows/ci.yml/badge.svg)](https://github.com/myaqub28/riskbook-cpp-market-simulator/actions/workflows/ci.yml)

RiskBook is a C++20 market microstructure simulator for studying order
matching, liquidity, algorithmic execution, transaction costs, and
portfolio risk.

The simulator models a single-asset continuous limit order book with
price-time priority, stochastic order arrivals, partial fills, and
order cancellations.

## Features

### Matching Engine

- Price-time-priority limit order book
- FIFO execution within individual price levels
- Market and limit order processing
- Partial fills and multi-level matching
- Maker-price execution
- Duplicate active order ID prevention
- Order cancellation by ID
- Best bid, best ask, spread, and market depth queries
- Execution reports and individual trade records

### Market Simulation

- Reproducible pseudorandom market event generation
- Exponentially distributed interarrival times
- Configurable order sizes and event probabilities
- Randomized limit order price placement
- Uniform random selection of active cancellation targets
- Configurable simulation length and random seed
- Independent random engines for event generation and cancellation selection

### Statistics and Validation

- Order flow and cancellation statistics
- Submitted and executed share volume
- Unfilled market order volume
- Runtime accounting consistency checks
- Processing throughput measurement
- 176 automated GoogleTest tests
- GitHub Actions continuous integration

## Requirements

- C++20-compatible compiler
- CMake 3.20 or newer
- Ninja
- GoogleTest

On Ubuntu, install the required build dependencies with:

```bash
sudo apt update
sudo apt install build-essential cmake ninja-build libgtest-dev
```

## Build

Clone the repository:

```bash
git clone https://github.com/myaqub28/riskbook-cpp-market-simulator.git
cd riskbook-cpp-market-simulator
```

Configure and compile a Release build:

```bash
cmake -S . -B build-release -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-release
```

## Run

Run the default simulation:

```bash
./build-release/riskbook
```

Specify the number of events and random seed:

```bash
./build-release/riskbook 100000 42
```

Run a one-million-event experiment:

```bash
./build-release/riskbook 1000000 42
```

### Command-Line Arguments

| Argument | Default | Description |
|---|---:|---|
| Events | 100000 | Number of simulated market events |
| Seed | 42 | Pseudorandom generator seed |

## Simulation Model

The default configuration uses the following parameters.

| Parameter | Value |
|---|---:|
| Reference price | $100.00 |
| Tick size | $0.01 |
| Minimum order quantity | 1 share |
| Maximum order quantity | 100 shares |
| Mean arrival rate | 100 events/second |
| Limit order probability | 60% |
| Market order probability | 25% |
| Cancellation probability | 15% |
| Buy probability | 50% |
| Maximum price offset | 10 ticks |

Market events arrive according to a homogeneous Poisson process with
exponentially distributed interarrival times.

Order quantities and limit price offsets are sampled from discrete
uniform distributions. Limit buy prices are placed at or below the
reference price, while limit sell prices are placed at or above it.

Cancellation events select uniformly among eligible active orders.
An attempted cancellation on an empty book leaves the book unchanged.

## Example Experiment

The following results were obtained from a one-million-event
simulation using the default configuration and random seed 42.

```bash
./build-release/riskbook 1000000 42
```

| Metric | Result |
|---|---:|
| Processed events | 1,000,000 |
| Simulated duration | 10,002.789317 seconds |
| Limit orders | 600,078 |
| Market orders | 249,891 |
| Cancellation attempts | 150,031 |
| Successful cancellations | 150,031 |
| Executed trades | 511,283 |
| Submitted volume | 42,923,172 shares |
| Traded volume | 13,037,614 shares |
| Unfilled market volume | 112 shares |
| Remaining active orders | 183,331 |
| Final best bid | $99.99 |
| Final best ask | $100.00 |
| Final spread | $0.01 |

All implemented runtime accounting checks passed.

## Preliminary Performance Results

The following measurements were collected using a single-threaded
Release build with seed 42.

| Events | Runtime (seconds) | Events/second | Final active orders |
|---:|---:|---:|---:|
| 1,000 | 0.000474 | 2,110,912 | 205 |
| 10,000 | 0.003895 | 2,567,427 | 1,804 |
| 100,000 | 0.097835 | 1,022,126 | 18,088 |
| 1,000,000 | 39.094064 | 25,579 | 183,331 |

### Measurement Environment

- Intel Core i5-12450H
- Ubuntu 26.04.1 LTS under WSL2
- GCC 15.2.0
- CMake 4.2.3
- Ninja 1.13.2
- C++20 Release build

Timing uses `std::chrono::steady_clock` around the simulation loop.
It includes event generation, matching, cancellations, statistics
collection, and per-event consistency checks. Report formatting and
simulator construction are excluded.

These preliminary measurements represent individual runs. Performance
depends on hardware, workload, compiler configuration, and order book
state.

Throughput decreases substantially at larger workloads as outstanding
orders accumulate. Linear searches within price-level queues are a
candidate for profiling and optimization.

## Architecture

| Component | Responsibility |
|---|---|
| `Order` | Order representation and validation |
| `PriceLevel` | FIFO order storage and aggregate quantity |
| `OrderBook` | Matching, execution, cancellation, and market depth |
| `Trade` | Individual execution records |
| `ExecutionResult` | Incoming order execution accounting |
| `SimulationConfig` | Simulation parameters and validation |
| `MarketEvent` | Generated event representation |
| `EventGenerator` | Stochastic market event generation |
| `ActiveOrderPool` | Random cancellation target selection |
| `MarketSimulator` | Simulation orchestration |
| `SimulationStats` | Market activity and execution metrics |

## Design Decisions

### Integer Price Representation

Prices use signed 64-bit integers representing one-cent ticks.
This avoids floating-point rounding errors during price comparisons
and matching.

### Price-Time Priority

Bid and ask levels are stored in sorted maps. Each price level maintains
a FIFO linked list of resting orders.

Incoming orders execute against the best available opposing price.
Orders at the same price execute in arrival order.

Transactions occur at the resting order's price. Unfilled market order
quantities are canceled, while eligible limit order quantities remain
in the book.

### Active Order Indexing

An unordered map associates active order identifiers with their side
and price. This enables average constant-time ID lookup and duplicate
active order prevention.

Random cancellation selection uses a vector and hash map with
swap-and-pop removal, preserving the matching engine's separate FIFO
execution order.

### Reproducibility

Seeded pseudorandom generators support repeatable simulation experiments.
Separate generator states are maintained for background event generation
and cancellation target selection.

Reproducibility is tested within the same implementation and build
environment. Random distribution implementations may differ across
standard library implementations.

## Algorithmic Complexity

Let P denote the number of occupied price levels on one side of the
market and K the number of resting orders at a particular price level.

| Operation | Complexity |
|---|---|
| Best bid and ask retrieval | O(1) |
| Spread calculation | O(1) |
| Price-level quantity lookup | O(log P) |
| Resting order insertion | O(log P) average |
| Active order ID lookup | O(1) average |
| FIFO insertion and front removal | O(1) |
| Random cancellation target selection | O(1) expected |
| Cancellation pool removal | O(1) average |
| Order book cancellation | O(log P + K) average |

## Testing

Run the complete test suite:

```bash
ctest --test-dir build-release --output-on-failure
```

Run the simulator integration tests separately:

```bash
./build-release/riskbook_tests --gtest_filter='MarketSimulatorTest.*'
```

The automated test suite covers order validation, FIFO priority,
partial fills, multi-level execution, duplicate identifiers,
cancellations, arithmetic boundaries, stochastic event generation,
simulation reproducibility, and accounting consistency.

GitHub Actions builds and tests the project automatically.

## Current Limitations

- Single-asset simulation
- Fixed reference price
- Synthetic order flow without empirical market calibration
- Uniform cancellation selection
- No exchange latency or transaction fee model
- Outstanding orders may accumulate over longer simulations
- Linear cancellation searches within individual price levels

## Roadmap

- Cancellation performance profiling and optimization
- Repeated performance benchmarks
- Time-weighted average price execution
- Participation-of-volume execution
- Implementation shortfall and transaction cost analysis
- Mark-to-market profit and loss
- Value at Risk and Expected Shortfall
- CSV exports and Python visualization
- Technical report covering methodology, experiments, and limitations

## Scope

RiskBook is an educational research project for studying financial
market mechanics through simulation. It does not connect to live
exchanges or execute real financial transactions.