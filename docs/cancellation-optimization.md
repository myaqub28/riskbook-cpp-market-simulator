# Optimizing Order Cancellation in a C++20 Limit Order Book

**Project:** RiskBook  
**Author:** Muhammad Ikhlas Yaqub  
**Date:** December 2026

## Abstract

This investigation evaluates the performance impact of replacing
linear order cancellation searches with iterator-based indexing in a
C++20 limit order book.

Initial profiling attributed 98.82% of sampled CPU time to the
price-level cancellation function during a one-million-event simulation.

The original implementation was modified to retain stable linked-list
iterators inside the active order index, allowing direct removal of
resting orders while preserving price-time priority.

Across five repetitions of the one-million-event workload, median
runtime decreased from 34.839042 seconds to 0.582801 seconds. This
corresponds to a 59.78-fold speedup and a 98.33% runtime reduction.

Recorded financial metrics remained consistent across all 30 paired
benchmark measurements. The optimized implementation also passed 186
automated tests under Debug, Release, and sanitizer-enabled builds.

## 1. Objective

The objective was to investigate declining simulation throughput as
the number of outstanding orders increased and determine whether a
change in the cancellation data structure could improve performance
without altering the matching engine's financial behavior.

The investigation addressed three questions.

1. Which operation accounts for the largest share of execution time?
2. Can the cost of locating an order within a price level be eliminated?
3. Does the optimized implementation preserve observed execution outcomes?

## 2. Original Architecture

RiskBook models a continuous single-asset limit order book using
price-time priority.

Bid and ask price levels are maintained in separate sorted maps.
Each occupied price level contains a FIFO linked list of resting
orders and a cached aggregate share quantity.

The original implementation maintained an additional hash-based
active order index containing each active order's side and price.

| Component | Data structure |
|---|---|
| Bid price levels | Descending `std::map` |
| Ask price levels | Ascending `std::map` |
| FIFO order queue | `std::list<Order>` |
| Active order index | `std::unordered_map` |
| Random cancellation pool | Vector and hash map |

### 2.1 Original cancellation procedure

Cancellation required the following operations.

1. Look up the order identifier in the active order index.
2. Retrieve its side and price.
3. Locate the corresponding price level.
4. Search the linked list for the requested order.
5. Remove the order and update aggregate quantity.
6. Remove the active index entry.
7. Remove the price level if it becomes empty.

The fourth operation required a linear search through the price-level
queue.

The original implementation used `std::find_if` to locate the
requested order.

```cpp
auto it = std::find_if(
    orders_.begin(),
    orders_.end(),
    [id](const Order& order) {
        return order.id == id;
    }
);
```

Let P represent the number of occupied price levels on one side of
the market and K represent the number of orders at the selected
price level.

Assuming average constant-time hash lookup, the original cancellation
complexity was:

**O(log P + K)**

As resting orders accumulated within the simulated price range,
the number of linked-list elements potentially examined during
cancellation increased.

## 3. Profiling and Bottleneck Identification

GNU gprof was used to investigate execution costs in separately
instrumented builds.

The profiling configuration included optimization, debugging symbols,
and profiling instrumentation.

| Workload | Price-level cancellation self time | Sampled CPU share |
|---:|---:|---:|
| 500,000 events | 9.16 s | 97.34% |
| 1,000,000 events | 39.21 s | 98.82% |

The results identified `PriceLevel::cancelOrder()` as the dominant
sampled execution cost.

The simulator's fixed reference price and bounded price offsets
concentrate resting liquidity within a relatively small number of
price levels. Under the selected event probabilities, outstanding
orders accumulate throughout the simulation.

This workload exposes the scaling cost of repeated linear searches
within increasingly populated price-level queues.

## 4. Optimization Design

The active order index was extended to retain an iterator pointing
directly to each resting order's linked-list element.

```cpp
struct OrderLocation {
    Side side;
    Price price;
    PriceLevel::OrderIterator position;
};
```

The iterator is obtained when the order is inserted into its
price-level queue.

```cpp
const auto position = orders_.insert(
    orders_.end(),
    order
);
```

The resulting position is stored in the active order index.

During cancellation, the matching engine retrieves the stored iterator
and directly removes the corresponding linked-list element.

```cpp
void PriceLevel::eraseIndexedOrder(OrderIterator position) {
    totalQuantity_ -= position->quantity;
    orders_.erase(position);
}
```

### 4.1 Iterator validity

The implementation relies on the iterator stability properties of
`std::list`.

Inserting additional orders does not invalidate existing element
iterators. Removing an order invalidates the iterator associated with
that element while preserving iterators to other resting orders.

Partial executions update the remaining quantity of an existing node,
allowing its iterator to remain valid.

Complete executions and cancellations remove the corresponding entry
from the active order index.

Copy and move operations for the order book are explicitly disabled
in the current implementation to avoid unsupported ownership and
iterator-lifetime scenarios.

### 4.2 Exception safety

The active order index reserves an entry before inserting a resting
order into its price level.

If insertion fails, the reserved index entry is removed. Newly created
empty price levels are also removed when their insertion fails.

This rollback behavior helps maintain consistency between the active
order index and price-level containers.

### 4.3 Complexity comparison

| Operation | Baseline | Optimized |
|---|---|---|
| Active order lookup | O(1) average | O(1) average |
| Price-level lookup | O(log P) | O(log P) |
| Locate order within queue | O(K) | O(1) |
| Remove located list element | O(1) | O(1) |
| Complete book cancellation | O(log P + K) average | O(log P) average |

The optimization removes the linear queue search from the order book's
cancellation path.

The standalone price-level cancellation-by-ID interface retains its
linear search for callers without an indexed position.

The optimized architecture requires additional storage for one
linked-list iterator per active order. The memory cost was not
independently measured in this experiment.

## 5. Experimental Methodology

### 5.1 Hardware and software environment

| Component | Configuration |
|---|---|
| Processor | Intel Core i5-12450H |
| Architecture | x86-64 |
| Environment | Ubuntu 26.04.1 LTS under WSL2 |
| Memory visible to WSL | 3.7 GiB |
| Compiler | GCC 15.2.0 |
| Language standard | C++20 |
| CMake | 4.2.3 |
| Ninja | 1.13.2 |
| Benchmark build | Release |
| Execution model | Single-threaded |

### 5.2 Simulation parameters

| Parameter | Value |
|---|---:|
| Random seed | 42 |
| Reference price | $100.00 |
| Tick size | $0.01 |
| Minimum order quantity | 1 share |
| Maximum order quantity | 100 shares |
| Average arrival rate | 100 events/second |
| Limit order probability | 60% |
| Market order probability | 25% |
| Cancellation probability | 15% |
| Buy probability | 50% |
| Maximum price offset | 10 ticks |

Market events were generated using exponentially distributed
interarrival times, discrete event-type probabilities, and uniformly
distributed order quantities and price offsets.

The same random seed was retained across both implementations to
control the generated market event stream.

### 5.3 Benchmark design

Six workload sizes were evaluated.

- 10,000 events
- 50,000 events
- 100,000 events
- 250,000 events
- 500,000 events
- 1,000,000 events

Each workload was executed five times per implementation, following
a separate 10,000-event warm-up run for each implementation.

The complete experiment consisted of 60 measured simulations
covering 19.1 million market events, excluding warm-up runs.

Timing was collected using `std::chrono::steady_clock` around the
C++ simulation loop.

The measured interval included:

- Market event generation
- Order submission and matching
- Cancellation selection and processing
- Statistics collection
- Per-event active order consistency checks

Simulator construction, final accounting verification, report
formatting, and Python process-launch overhead were excluded.

The baseline and optimized experiments were performed in separate
batches.

### 5.4 Performance metrics

Median runtime was selected as the primary performance measurement
to reduce sensitivity to isolated timing fluctuations.

Speedup was calculated as:

$$
S = \frac{T_{\text{baseline}}}{T_{\text{optimized}}}
$$

Percentage runtime reduction was calculated as:

$$
R = \left(1 -
\frac{T_{\text{optimized}}}{T_{\text{baseline}}}\right)
\times 100
$$

Throughput was calculated as:

$$
Q = \frac{N_{\text{events}}}{T_{\text{runtime}}}
$$

Individual measurements were retained to support further analysis
of runtime variability.

## 6. Results

### 6.1 Runtime comparison

| Events | Baseline median (s) | Optimized median (s) | Speedup | Runtime reduction |
|---:|---:|---:|---:|---:|
| 10,000 | 0.004548 | 0.002274 | 2.00x | 50.00% |
| 50,000 | 0.035545 | 0.011094 | 3.20x | 68.79% |
| 100,000 | 0.105190 | 0.032468 | 3.24x | 69.13% |
| 250,000 | 2.033772 | 0.104888 | 19.39x | 94.84% |
| 500,000 | 5.125817 | 0.425856 | 12.04x | 91.69% |
| 1,000,000 | 34.839042 | 0.582801 | 59.78x | 98.33% |

![Runtime scaling comparison](figures/runtime_scaling.png)

The optimized implementation achieved lower median runtime at every
measured workload.

At one million events, median runtime decreased from approximately
34.84 seconds to 0.58 seconds.

The horizontal axis represents ordered workload categories. Adjacent
categories do not represent equal numerical increases in event count.
The vertical runtime axis uses a logarithmic scale.

### 6.2 Processing throughput

| Events | Baseline events/sec | Optimized events/sec |
|---:|---:|---:|
| 10,000 | 2,198,833 | 4,397,019 |
| 50,000 | 1,406,656 | 4,506,794 |
| 100,000 | 950,657 | 3,079,997 |
| 250,000 | 122,924 | 2,383,486 |
| 500,000 | 97,545 | 1,174,106 |
| 1,000,000 | 28,703 | 1,715,852 |

![Processing throughput comparison](figures/throughput_scaling.png)

The optimized engine sustained a median throughput of approximately
1.72 million events per second during the one-million-event workload.

The highest observed median throughput occurred at 50,000 events,
where the optimized implementation processed approximately 4.51
million events per second.

These figures are specific to the measured hardware, configuration,
and synthetic workload.

### 6.3 Speedup

![Measured cancellation optimization speedup](figures/cancellation_speedup.png)

The largest measured improvement occurred at one million events,
where the ratio of baseline to optimized median runtime reached 59.78.

The speedup generally increased at larger workloads, although the
relationship was not monotonic.

The 500,000-event workload produced a smaller speedup than the
250,000-event workload. Additional measurements would be required to
isolate the causes of this variation.

### 6.4 Runtime variability

![Runtime variability across five repetitions](figures/runtime_variability.png)

Each group displays individual runtime measurements, the observed
minimum-to-maximum range, and the median.

For the one-million-event workload:

| Statistic | Baseline | Optimized |
|---|---:|---:|
| Minimum runtime | 33.236703 s | 0.543466 s |
| Maximum runtime | 37.851899 s | 0.989511 s |
| Mean runtime | 35.161333 s | 0.688952 s |
| Median runtime | 34.839042 s | 0.582801 s |
| Sample standard deviation | 1.751247 s | 0.194170 s |

The optimized implementation exhibited considerably lower absolute
runtime variability at this workload, although its variability
relative to the mean was higher.

The gap between baseline and optimized runtime remained substantial
across the observed measurement ranges.

## 7. Post-Optimization Profiling

The one-million-event experiment was repeated using an instrumented
build of the optimized implementation.

| Function | Sampled self-time share |
|---|---:|
| `ActiveOrderPool::add()` | 21.57% |
| `OrderBook::submitOrder()` | 17.65% |
| `OrderBook::cancelOrder()` | 15.69% |
| `ActiveOrderPool::remove()` | 5.88% |
| `EventGenerator::next()` | 1.96% |
| `PriceLevel::eraseIndexedOrder()` | 1.96% |

The optimized profile showed a broader distribution of computational
cost across order submission, cancellation, indexing, and event
generation.

The original price-level linear search was eliminated from the
indexed cancellation path.

The optimized run produced approximately 51 CPU-time samples.
Consequently, individual percentages have limited precision and should
be interpreted cautiously.

Profiling results are used to investigate computational costs.
Reported speedups are calculated separately from the repeated
Release-build experiments.

## 8. Correctness and Memory Safety

### 8.1 Automated testing

The optimized implementation passed 186 automated tests in each of
the following build configurations.

| Configuration | Tests passed |
|---|---:|
| Debug | 186/186 |
| Release | 186/186 |
| AddressSanitizer and UndefinedBehaviorSanitizer | 186/186 |

Additional regression tests covered:

- Cancellation of orders within populated FIFO queues
- Preservation of neighboring iterators
- Repeated cancellation attempts
- Cancellation following partial execution
- Order ID reuse following cancellation and complete execution
- FIFO execution after arbitrary removal
- Large active order populations
- Repeated price-level creation and destruction
- Disabled copy and move operations

A separate 100,000-event sanitizer-enabled simulation completed
without reported memory safety or undefined behavior errors.

### 8.2 Financial metric equivalence

The benchmark comparison program verified equality of recorded
financial metrics across all 30 paired workload repetitions.

Selected results from the one-million-event workload are shown below.

| Metric | Baseline | Optimized |
|---|---:|---:|
| Limit orders | 600,078 | 600,078 |
| Market orders | 249,891 | 249,891 |
| Successful cancellations | 150,031 | 150,031 |
| Executed trades | 511,283 | 511,283 |
| Submitted volume | 42,923,172 | 42,923,172 |
| Traded volume | 13,037,614 | 13,037,614 |
| Remaining active orders | 183,331 | 183,331 |
| Final best bid | $99.99 | $99.99 |
| Final best ask | $100.00 | $100.00 |

The automated comparisons establish consistency of the recorded
aggregate metrics. Separate regression tests verify selected
order-level matching and FIFO behavior.

Exhaustive trade-by-trade equivalence across every benchmark run
was not evaluated.

## 9. Reproducing the Experiment

### 9.1 Source revisions

| Implementation | Git commit |
|---|---|
| Baseline with benchmarking program | `6818697` |
| Iterator-based implementation | `94463bc` |
| Recorded optimized measurements | `c82d07a` |

The baseline and optimized revisions can be built in separate Git
worktrees.

```bash
git worktree add --detach ../riskbook-baseline 6818697
git worktree add --detach ../riskbook-optimized 94463bc
```

Configure each worktree using the same Release build configuration.

```bash
cmake -S . -B build-release -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-release
ctest --test-dir build-release --output-on-failure
```

The baseline revision includes the previously recorded baseline CSV
files. Archive those files inside the temporary baseline worktree
before regenerating measurements because the benchmark program
prevents overwriting existing results.

```bash
mkdir -p benchmarks/archived
mv benchmarks/results/baseline_*.csv benchmarks/archived/
python3 benchmarks/run_benchmarks.py --label baseline
```

From the optimized worktree, generate the optimized measurements.

```bash
python3 benchmarks/run_benchmarks.py --label optimized
```

Use the comparison script from the current revision with both sets
of raw results available in the same results directory.

```bash
python3 benchmarks/compare_benchmarks.py
```

### 9.2 Regenerating visualizations

From a checkout containing the recorded measurements and plotting
scripts, create a Python virtual environment.

```bash
python3 -m venv .venv
source .venv/bin/activate
python -m pip install -r benchmarks/requirements.txt
python benchmarks/plot_benchmarks.py
```

### 9.3 Experimental data

- [Baseline raw measurements](../benchmarks/results/baseline_raw.csv)
- [Optimized raw measurements](../benchmarks/results/optimized_raw.csv)
- [Baseline summary](../benchmarks/results/baseline_summary.csv)
- [Optimized summary](../benchmarks/results/optimized_summary.csv)
- [Performance comparison](../benchmarks/results/performance_comparison.csv)

### 9.4 Supporting scripts

- [Benchmark runner](../benchmarks/run_benchmarks.py)
- [Performance comparison](../benchmarks/compare_benchmarks.py)
- [Visualization generator](../benchmarks/plot_benchmarks.py)

## 10. Limitations

The experiment has several limitations.

- Measurements were collected on a single hardware configuration.
- Each workload was repeated five times.
- A single market simulation seed was used.
- Baseline and optimized measurements were collected in separate batches.
- The simulation uses synthetic order flow and a fixed reference price.
- The default configuration permits outstanding orders to accumulate.
- The implementation is single-threaded.
- Memory consumption was not independently benchmarked.
- Profiling instrumentation introduces overhead.
- Aggregate metric equivalence does not establish exhaustive execution
  sequence equivalence.

The observed speedups depend on the distribution of order flow and
resting liquidity. Workloads with smaller price-level populations may
show smaller benefits from iterator-based cancellation.

Future experiments could evaluate multiple random seeds, alternative
price distributions, different cancellation probabilities, memory
consumption, and additional hardware configurations.

## 11. Conclusion

Replacing linear cancellation searches with stable linked-list
iterators substantially improved RiskBook's performance under the
evaluated workloads.

For one million simulated market events, median runtime decreased
from 34.839042 seconds to 0.582801 seconds, corresponding to a
59.78-fold speedup and a 98.33% reduction in runtime.

The implementation preserved the recorded financial outcomes and
passed the expanded automated test suite.

The results demonstrate how profiling, data structure selection,
algorithmic complexity analysis, and regression testing can guide
performance improvements in a financial simulation engine.