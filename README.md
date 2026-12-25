# RiskBook

[![RiskBook CI](https://github.com/myaqub28/riskbook-cpp-market-simulator/actions/workflows/ci.yml/badge.svg)](https://github.com/myaqub28/riskbook-cpp-market-simulator/actions/workflows/ci.yml)
![C++](https://img.shields.io/badge/C%2B%2B-20-00599C)
![Python](https://img.shields.io/badge/Python-3-3776AB)
![Build](https://img.shields.io/badge/Build-CMake-064F8C)
![Testing](https://img.shields.io/badge/Testing-GoogleTest-4285F4)

**A C++20 market microstructure simulator for studying order
matching, liquidity, algorithmic execution, and transaction costs.**

RiskBook implements a single-asset continuous limit order book
with price-time priority, stochastic market events, partial
executions, and indexed order cancellation.

The project combines C++ systems engineering with computational
finance experiments. Python scripts independently validate
experimental datasets, calculate statistical estimates, and
generate research visualizations.

## Project Highlights

| Metric | Result |
|---|---:|
| Automated tests | 283 |
| GoogleTest suites | 13 |
| Largest performance benchmark | 1,000,000 events |
| Measured speedup at one million events | 59.78× |
| Median runtime reduction at one million events | 98.33% |
| Execution strategy simulations | 7,000 |
| Paired execution experiments | 3,500 |
| Bootstrap resamples | 10,000 |

Performance measurements were collected on a single hardware
configuration. Execution research uses synthetic market data
and controlled simulation assumptions.

## Technical Reports

| Report | Focus |
|---|---|
| [Order Cancellation Optimization](docs/cancellation-optimization.md) | Profiling, data structures, algorithmic complexity, and performance benchmarks |
| [Execution Strategy Analysis](docs/execution-strategy-analysis.md) | TWAP execution, transaction costs, statistical inference, and liquidity sensitivity |

## Execution Strategy Research

RiskBook compares immediate market execution with a
time-weighted average price (TWAP) execution schedule
using paired market simulations.

Each strategy pair shares the same initial configuration
and random seed. Different seeds are used across experimental
observations within each configuration.

The baseline experiment evaluates a 10,000-share buy order
under 100 paired market scenarios.

The TWAP strategy distributes the requested quantity across
12 market orders over a 120-second execution window.

![Execution strategy research overview](docs/figures/execution_research_overview.png)

### Baseline Results

| Metric | Immediate | TWAP |
|---|---:|---:|
| Mean execution cost (USD) | 531.18 | 372.13 |
| Median execution cost (USD) | 528.25 | 384.22 |
| Mean execution cost (bps) | 5.312 | 3.721 |
| Full completion rate | 100% | 100% |

TWAP reduced mean execution costs by approximately 29.94%
under the baseline simulation configuration.

| Paired savings statistic | Result |
|---|---:|
| Mean savings | $159.04 |
| Mean savings in basis points | 1.590 |
| Standard deviation | $35.54 |
| Standard error | $3.55 |
| Student's t 95% confidence interval | $151.99–$166.10 |
| Bootstrap 95% confidence interval | $151.98–$165.98 |

The statistical analysis uses paired execution differences
and 10,000 bootstrap resamples.

### Order Size Sensitivity

Nine parent order quantities ranging from 100 to 50,000
shares were evaluated across 900 paired experiments.

![Order size sensitivity](docs/figures/order_size_sensitivity_overview.png)

The observed TWAP win rate increased from 69% at 100 shares
to 100% at 2,500 shares.

At 50,000 shares, immediate execution filled an average of
56.14% of the requested quantity, while TWAP completed all
evaluated parent orders.

Execution cost comparisons require complete execution under
both strategies. Configurations without comparable pairs
are reported as unavailable.

### Market Activity and Execution Duration

A full factorial sensitivity study evaluates five background
arrival rates and five execution durations across 2,500
paired experiments.

![Market activity sensitivity](docs/figures/market_activity_overview.png)

At 10 background events per second, extending the execution
window from 15 to 240 seconds increased the mean TWAP fill
rate from 43.09% to 100%.

The experiments demonstrate how order size, available
liquidity, and execution timing interact within the
simulated market.

The fixed reference price and synthetic order-flow model
limit generalization to real financial markets.

[Read the full execution strategy research report](docs/execution-strategy-analysis.md)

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

### Algorithmic Execution

- Parent and child order representation
- Immediate market execution
- Time-weighted average price (TWAP) scheduling
- Integer-preserving order quantity distribution
- Configurable execution duration and slice count
- Scheduled market order submission
- Independent strategy simulation instances
- Arrival bid, ask, and midpoint recording
- Partial execution and completion tracking

### Transaction Cost Analysis

- Volume-weighted average execution price
- Executed notional value
- Direction-adjusted execution costs
- Execution costs in dollars and basis points
- Paired execution savings
- Average fill rates and full completion rates
- Conditional comparisons for fully executed orders

### Computational Research

- Reproducible paired simulation experiments
- Common random numbers across strategy comparisons
- Order size sensitivity analysis
- Market activity and duration sensitivity analysis
- Descriptive statistics and confidence intervals
- Percentile bootstrap resampling
- CSV dataset generation
- Independent Python financial validation
- Research visualization generation in PNG and SVG formats

### Statistics and Validation

- Order flow and cancellation statistics
- Submitted and executed share volume
- Unfilled market order volume
- Runtime accounting consistency checks
- Processing throughput measurements
- 283 automated GoogleTest tests
- Debug and Release build verification
- AddressSanitizer and UndefinedBehaviorSanitizer verification
- GitHub Actions continuous integration
- Automated experimental dataset validation
- Reproducible performance benchmarking

## Getting Started

### Requirements

- C++20-compatible compiler
- CMake 3.20 or newer
- Ninja
- GoogleTest for automated testing
- Python 3 for research validation and analysis
- Matplotlib and NumPy for visualization generation

Install the C++ build dependencies on Ubuntu:

```bash
sudo apt update

sudo apt install -y \
    g++ \
    cmake \
    ninja-build \
    libgtest-dev \
    python3 \
    python3-venv \
    python3-pip
```

### Build

Clone the repository:

```bash
git clone https://github.com/myaqub28/riskbook-cpp-market-simulator.git
cd riskbook-cpp-market-simulator
```

Configure and compile a Release build:

```bash
cmake -S . -B build-release -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DBUILD_TESTING=ON

cmake --build build-release --parallel 4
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

### Execution Strategy Comparison

Run a paired comparison between immediate execution and TWAP.

```bash
./build-release/riskbook_compare
```

Example output using random seed 42:

| Metric | Immediate | TWAP |
|---|---:|---:|
| Requested shares | 10,000 | 10,000 |
| Executed shares | 10,000 | 10,000 |
| Child orders | 1 | 12 |
| Trades | 202 | 216 |
| Fill rate | 100% | 100% |
| Arrival midpoint (USD) | 99.985000 | 99.985000 |
| Average execution price (USD) | 100.052217 | 100.039034 |
| Execution cost (USD) | 672.17 | 540.34 |
| Execution cost (bps) | 6.722708 | 5.404211 |

This example represents one simulation seed. The research
results above aggregate observations across 100 baseline seeds.

### Research Executables

| Executable | Purpose |
|---|---|
| `riskbook` | Configurable market event simulation |
| `riskbook_compare` | Single paired execution comparison |
| `riskbook_experiments` | Baseline execution experiments |
| `riskbook_order_size_sensitivity` | Order quantity sensitivity |
| `riskbook_market_activity` | Market activity and duration sensitivity |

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

## Reproducing the Execution Research

Run all commands from the repository root after compiling
the Release build.

The following commands regenerate the experimental CSV
datasets and may overwrite existing research outputs.

### Generate Experimental Data

```bash
./build-release/riskbook_experiments

./build-release/riskbook_order_size_sensitivity

./build-release/riskbook_market_activity
```

### Validate Financial Results

```bash
python3 scripts/validate_execution_results.py

python3 scripts/validate_order_size_sensitivity.py

python3 scripts/validate_market_activity.py
```

### Calculate Statistical Estimates

```bash
python3 scripts/analyze_execution_results.py
```

### Generate Research Visualizations

Create and activate a Python virtual environment.

```bash
python3 -m venv .venv
source .venv/bin/activate
python -m pip install -r benchmarks/requirements.txt
```

Generate the research figures.

```bash
python scripts/plot_execution_results.py
python scripts/plot_order_size_sensitivity.py
python scripts/plot_market_activity.py
```

### Experimental Datasets

| Dataset | Contents |
|---|---|
| [Execution comparison](data/experiments/execution_comparison.csv) | 100 paired baseline observations |
| [Execution statistics](data/experiments/execution_statistics.csv) | Descriptive statistics and confidence intervals |
| [Order size observations](data/experiments/order_size_observations.csv) | 900 paired observations |
| [Order size summary](data/experiments/order_size_summary.csv) | Nine order size configurations |
| [Market activity observations](data/experiments/market_activity_observations.csv) | 2,500 paired observations |
| [Market activity summary](data/experiments/market_activity_summary.csv) | 25 market configurations |

The complete workflow includes 7,000 strategy simulations.
Repeated baseline configurations are used to check consistency
across experiments.

Exact numerical reproduction may depend on the compiler,
standard library, and software environment.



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
| `ParentOrder` | Requested strategy order quantity and direction |
| `ScheduledOrder` | Child order quantity and submission time |
| `TwapStrategy` | Time-based scheduling and quantity allocation |
| `TwapExecutor` | Scheduled execution against a simulated market |
| `StrategyExecution` | Individual strategy execution information |
| `ExecutionReport` | Parent execution results and arrival prices |
| `ExecutionMetrics` | Execution costs, average prices, and fill calculations |
| `ExecutionComparison` | Paired strategy comparisons and savings |
| `ExecutionExperiment` | Reproducible execution experiment orchestration |

### Execution Research Pipeline

```mermaid
flowchart TD
    A[Simulation configuration] --> B[Event generator]
    B --> C[Market simulator]
    C --> D[Limit order book]

    E[Parent order] --> F[Execution schedule]
    F --> G[Immediate execution]
    F --> H[TWAP execution]

    G --> I[Strategy executor]
    H --> I
    I --> C

    D --> J[Execution reports]
    J --> K[Execution metrics]
    K --> L[Paired experiment results]
    L --> M[CSV datasets]

    M --> N[Python validation]
    M --> O[Statistical analysis]
    M --> P[Research visualizations]
```

Each paired experiment creates separate market simulator
instances using the same initial configuration and random seed.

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
| MarketSimulator | 40 |
| TwapStrategy | 20 |
| TwapExecutor | 14 |
| ExecutionMetrics | 18 |
| ExecutionComparison | 14 |
| ExecutionExperiment | 9 |
| **Total** | **283** |

The test suite covers order validation, FIFO priority,
partial fills, multi-level matching, cancellation,
iterator lifetime, arithmetic boundaries, simulation
reproducibility, TWAP scheduling, execution accounting,
and transaction cost calculations.

All 283 tests passed locally under Debug, Release,
and sanitizer-enabled configurations.

### Continuous Integration

The GitHub Actions workflow is configured to:

1. Install build dependencies.
2. Configure a C++20 Release build.
3. Compile the simulation engine and applications.
4. Execute the GoogleTest suite.
5. Run the market simulator.
6. Generate experimental datasets in an isolated directory.
7. Independently validate execution research results.

[View the continuous integration workflow](.github/workflows/ci.yml)

### Additional Test Commands

Run the execution strategy tests.

```bash
./build-release/riskbook_tests \
    --gtest_filter='TwapStrategyTest.*:TwapExecutorTest.*'
```

Run the financial calculation and comparison tests.

```bash
./build-release/riskbook_tests \
    --gtest_filter='ExecutionMetricsTest.*:ExecutionComparisonTest.*:ExecutionExperimentTest.*'
```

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

- Single-asset simulation with a fixed reference price
- Synthetic order flow without historical market calibration
- Constant background arrival rates within each simulation
- Uniform random selection of cancellation targets
- No explicit exchange latency, commissions, or fee model
- No strategic participant response to execution activity
- Outstanding orders may accumulate during longer simulations
- Single-threaded matching engine
- Performance measurements collected on one hardware configuration
- Execution cost comparisons conditional on complete execution
- Opportunity costs of unexecuted quantities remain excluded

The current execution research evaluates buy-side parent orders
under controlled synthetic market conditions.

Detailed methodological limitations are discussed in the
[execution strategy analysis](docs/execution-strategy-analysis.md).

## Roadmap

### Execution and Transaction Costs

- Participation-of-volume (POV) execution
- Full implementation shortfall analysis
- Opportunity cost of incomplete execution
- Adaptive execution strategies

### Portfolio Accounting and Risk

- Cash and inventory accounting
- Mark-to-market profit and loss
- Value at Risk (VaR)
- Expected Shortfall (ES)
- Monte Carlo risk experiments

### Market Modeling and Research

- Stochastic reference price dynamics
- Time-varying market activity
- Liquidity stress scenarios
- Historical market data calibration
- Interactive research notebooks
- Interactive market visualization

## Scope

RiskBook is an educational and computational research project
for investigating financial market mechanics, execution
algorithms, and transaction costs.

The simulator does not connect to live exchanges or execute
real financial transactions.

All reported financial results originate from synthetic
market simulations.
