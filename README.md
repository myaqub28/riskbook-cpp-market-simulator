# RiskBook

[![RiskBook CI](https://github.com/myaqub28/riskbook-cpp-market-simulator/actions/workflows/ci.yml/badge.svg)](https://github.com/myaqub28/riskbook-cpp-market-simulator/actions/workflows/ci.yml)
![C++](https://img.shields.io/badge/C%2B%2B-20-00599C)
![Build](https://img.shields.io/badge/Build-CMake-064F8C)
![Testing](https://img.shields.io/badge/Testing-GoogleTest-4285F4)

RiskBook is a C++20 market microstructure simulator for investigating
order matching, liquidity, algorithmic execution, transaction costs,
and portfolio risk.

The engine models a single-asset continuous limit order book with
price-time priority, stochastic order arrivals, partial executions,
and order cancellations.

## Engineering Highlights

- **59.78× speedup** on a one-million-event simulation through
  iterator-based order cancellation.
- **98.33% reduction in median runtime**, from 34.84 seconds to
  0.58 seconds on the measured workload.
- **1.72 million events per second** in the optimized million-event
  experiment using a single-threaded Release build.
- **19.1 million measured market events** across 60 benchmark runs.
- **186 automated tests** passing under Debug, Release, and
  sanitizer-enabled configurations.

## Performance Investigation

Initial GNU gprof measurements attributed 98.82% of sampled CPU time
to linear cancellation searches within price-level queues.

The active order index was extended to store stable linked-list
iterators, allowing direct removal of resting orders while preserving
FIFO matching priority.

![RiskBook performance benchmark overview](docs/figures/performance_overview.png)

### Measured Results

Each workload was executed five times per implementation using
random seed 42. Reported runtimes are medians.

| Market events | Baseline | Optimized | Speedup |
|---:|---:|---:|---:|
| 10,000 | 0.004548 s | 0.002274 s | 2.00× |
| 50,000 | 0.035545 s | 0.011094 s | 3.20× |
| 100,000 | 0.105190 s | 0.032468 s | 3.24× |
| 250,000 | 2.033772 s | 0.104888 s | 19.39× |
| 500,000 | 5.125817 s | 0.425856 s | 12.04× |
| 1,000,000 | 34.839042 s | 0.582801 s | 59.78× |

Measurements were collected on an Intel Core i5-12450H using GCC
15.2.0 under Ubuntu 26.04.1 LTS through WSL2.

Recorded financial metrics matched across all 30 paired benchmark
measurements. Performance depends on hardware, compiler settings,
workload characteristics, and resting order populations.

### Research and Supporting Data

- [Technical optimization report](docs/cancellation-optimization.md)
- [Benchmark comparison](benchmarks/results/performance_comparison.csv)
- [Baseline measurements](benchmarks/results/baseline_raw.csv)
- [Optimized measurements](benchmarks/results/optimized_raw.csv)
- [Benchmark runner](benchmarks/run_benchmarks.py)
- [Visualization generator](benchmarks/plot_benchmarks.py)

## Features

### Matching Engine

- Price-time-priority limit order book
- FIFO execution within individual price levels
- Market and limit order processing
- Partial fills and multi-level matching
- Maker-price execution
- Hash-based active order indexing
- Direct iterator-based order cancellation
- Duplicate active order ID prevention
- Best bid, best ask, spread, and market depth queries
- Execution reports and individual trade records

### Market Simulation

- Reproducible stochastic market event generation
- Exponentially distributed interarrival times
- Configurable order quantities and event probabilities
- Randomized limit order price placement
- Uniform random selection of active cancellation targets
- Configurable simulation length and random seed
- Separate pseudorandom generator states for event generation
  and cancellation selection

### Statistics and Validation

- Order flow and cancellation statistics
- Submitted and executed share volume
- Unfilled market order volume
- Runtime accounting consistency checks
- Processing throughput measurement
- Automated unit and integration testing with GoogleTest
- AddressSanitizer and UndefinedBehaviorSanitizer verification
- GitHub Actions continuous integration
- Automated Python benchmark analysis and visualization

## Getting Started

### Requirements

- C++20-compatible compiler
- CMake 3.20 or newer
- Ninja
- GoogleTest
- Python 3.9 or newer for benchmark scripts

Install the C++ build dependencies on Ubuntu:

```bash
sudo apt update
sudo apt install build-essential cmake ninja-build libgtest-dev
```

### Build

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

### Run

Run the default simulation:

```bash
./build-release/riskbook
```

Specify an event count and random seed:

```bash
./build-release/riskbook 100000 42
```

Run a one-million-event simulation:

```bash
./build-release/riskbook 1000000 42
```

| Argument | Default | Description |
|---|---:|---|
| Events | 100000 | Number of simulated market events |
| Seed | 42 | Pseudorandom generator seed |

## Example Simulation

The following results were obtained using one million events and
random seed 42.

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

Bid and ask levels are stored in sorted maps. Each price level
maintains a FIFO linked list of resting orders.

Incoming orders execute against the best available opposing price.
Orders at the same price execute in arrival order.

Transactions occur at the resting order's price. Unfilled market
order quantities are canceled, while eligible limit order quantities
remain in the book.

### Iterator-Based Cancellation

An unordered map associates each active order identifier with its
side, price, and linked-list iterator.

The stored iterator enables constant-time removal of a located
order within its price level. The complete cancellation operation
also requires locating the corresponding price level.

Partial executions preserve existing order iterators. Complete
executions and cancellations remove the associated active index
entries.

Random cancellation selection uses a separate vector and hash map
with swap-and-pop removal while preserving the order book's FIFO
execution priority.

### Reproducibility

Seeded pseudorandom generators support repeatable simulation
experiments.

Separate generator states are maintained for background event
generation and cancellation target selection.

Reproducibility is tested within the same implementation and build
environment. Random distribution implementations may differ across
standard library implementations.

## Algorithmic Complexity

Let P denote the number of occupied price levels on one side of
the market.

| Operation | Complexity |
|---|---|
| Best bid and ask retrieval | O(1) |
| Spread calculation | O(1) |
| Price-level quantity lookup | O(log P) |
| Resting order insertion | O(log P) average |
| Active order ID lookup | O(1) average |
| FIFO insertion and front removal | O(1) |
| Indexed price-level removal | O(1) |
| Random cancellation target selection | O(1) expected |
| Cancellation pool removal | O(1) average |
| Order book cancellation | O(log P) average |

## Testing

Run the complete automated test suite:

```bash
ctest --test-dir build-release --output-on-failure
```

Run individual test suites:

```bash
./build-release/riskbook_tests --gtest_filter='OrderBookTest.*'
./build-release/riskbook_tests --gtest_filter='MarketSimulatorTest.*'
```

### Test Coverage

| Test suite | Tests |
|---|---:|
| Order | 11 |
| PriceLevel | 29 |
| OrderBook | 65 |
| ExecutionResult | 20 |
| SimulationConfig | 12 |
| EventGenerator | 16 |
| ActiveOrderPool | 15 |
| MarketSimulator | 18 |
| **Total** | **186** |

The test suite covers order validation, FIFO priority, partial fills,
multi-level execution, cancellation, duplicate identifiers, iterator
lifetime, arithmetic boundaries, simulation reproducibility, and
accounting consistency.

GitHub Actions automatically builds and tests the project.

## Benchmark Visualization

The recorded experimental data is included in the repository.

Install the visualization dependencies using a virtual environment:

```bash
python3 -m venv .venv
source .venv/bin/activate
python -m pip install -r benchmarks/requirements.txt
```

Regenerate the benchmark comparison and figures:

```bash
python benchmarks/compare_benchmarks.py
python benchmarks/plot_benchmarks.py
```

The pinned plotting environment was generated using Python 3.14.

For instructions on reproducing the original and optimized benchmark
experiments, see the
[technical report](docs/cancellation-optimization.md).

## Current Limitations

- Single-asset simulation
- Fixed reference price
- Synthetic order flow without empirical market calibration
- Uniform cancellation selection
- No exchange latency or transaction fee model
- Outstanding orders may accumulate over longer simulations
- Single-threaded matching engine
- Benchmark results collected on one hardware configuration

## Roadmap

- Time-weighted average price execution
- Participation-of-volume execution
- Implementation shortfall and transaction cost analysis
- Mark-to-market profit and loss
- Value at Risk and Expected Shortfall
- Monte Carlo risk experiments
- Financial simulation CSV exports
- Python notebooks for quantitative analysis
- Interactive market visualization
- Comprehensive technical research report

## Scope

RiskBook is an educational research project for studying financial
market mechanics. It does not connect to live exchanges or execute
real financial transactions.