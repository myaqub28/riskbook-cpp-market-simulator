# RiskBook

**What happens behind the scenes when you buy a stock?**

RiskBook is a simulated financial exchange I built from the ground up
to investigate how financial markets work, how computers execute trades,
and how different trading decisions affect costs and financial risk.

The project brings together computer science, mathematics, statistics,
and finance. It recreates the process of buyers and sellers submitting
orders, matching trades, managing money, and responding to changing
market conditions.

Everything takes place inside a controlled simulation. No real money
or live trading accounts are involved.

[![RiskBook CI](https://github.com/myaqub28/riskbook-cpp-market-simulator/actions/workflows/ci.yml/badge.svg)](https://github.com/myaqub28/riskbook-cpp-market-simulator/actions/workflows/ci.yml)
[![Release](https://img.shields.io/github/v/release/myaqub28/riskbook-cpp-market-simulator)](https://github.com/myaqub28/riskbook-cpp-market-simulator/releases)
![C++](https://img.shields.io/badge/C%2B%2B-20-00599C)
![Python](https://img.shields.io/badge/Python-3-3776AB)
![Build](https://img.shields.io/badge/Build-CMake-064F8C)
![Testing](https://img.shields.io/badge/Testing-GoogleTest-4285F4)

[Explore the research](#what-i-discovered) ·
[See the performance improvements](#making-the-simulator-faster) ·
[Technical reports](#technical-reports) ·
[Run the simulator](#getting-started) ·
[Latest release](https://github.com/myaqub28/riskbook-cpp-market-simulator/releases/latest)

---

## RiskBook at a glance

| Achievement | What it means |
|---|---|
| **59.78× faster simulation** | An optimization reduced the median time required to process one million market events from 34.84 seconds to 0.58 seconds on the benchmark computer. |
| **1,000,000 market events** | The largest performance experiment simulated one million trading events in a single run. |
| **937 automated tests** | Hundreds of checks verify that orders, calculations, financial restrictions, and research tools behave as intended. |
| **14,400 risk experiment observations** | I investigated how different financial restrictions affect the ability to complete trades. |
| **3 trading strategies** | I compared different ways of purchasing or selling large quantities of stock. |
| **90 research figures** | I transformed simulation results into visual explanations of market behavior and financial risk. |
| **Reproducible experiments** | Automated research pipelines repeat experiments and verify that the results remain consistent. |

## Why I built RiskBook

Buying a stock can appear as simple as clicking a button. Behind that
button, a financial exchange must determine who is willing to sell,
how many shares are available, which orders receive priority, and
what price each participant pays.

That raised several questions for me.

- What happens when someone wants to buy more shares than are available?
- Why might purchasing a large quantity of stock increase the price?
- Could dividing a purchase into smaller transactions reduce its cost?
- What happens when a trader runs out of money halfway through an order?
- How can a computer process millions of market events efficiently?
- How can I verify that the financial calculations are correct?

I developed RiskBook to explore these questions through software
engineering and controlled computational experiments.

The project grew from a matching engine into a research environment
where I could implement algorithms, measure their performance, test
financial assumptions, and investigate how different decisions affect
trading outcomes.

## How a stock exchange works

Imagine three people selling shares of the same company.

| Seller | Shares available | Asking price per share |
|---|---:|---:|
| Seller A | 400 | $100.00 |
| Seller B | 300 | $100.05 |
| Seller C | 500 | $100.10 |

Now imagine someone wants to purchase 1,000 shares immediately.

There are only 400 shares available at the lowest price. The exchange
must purchase the remaining shares from sellers asking for higher prices.

| Purchase | Calculation | Cost |
|---|---|---:|
| First 400 shares | 400 × $100.00 | $40,000 |
| Next 300 shares | 300 × $100.05 | $30,015 |
| Final 300 shares | 300 × $100.10 | $30,030 |
| **Total** | **1,000 shares** | **$100,045** |

The buyer spends **$45 more** than they would have spent if all
1,000 shares had been available at the original $100 price.

This simplified example illustrates why the amount of stock available
at each price matters. A large purchase can consume the cheapest
available shares and require trading at progressively higher prices.

RiskBook simulates this process while other participants continuously
submit and cancel orders.

## How RiskBook works

```mermaid
flowchart TD
    A["Simulated buyers and sellers"] --> B["Orders enter the market"]
    B --> C["Order book organizes available prices"]
    D["Trading strategy"] --> E["Financial risk checks"]
    E -->|Approved| F["Submit an order"]
    E -->|Rejected| G["Record the rejection"]
    F --> C
    C --> H["Match buyers and sellers"]
    H --> I["Update cash and share ownership"]
    I --> J["Measure costs, performance and risk"]
    G --> J
    J --> K["Analyze results and generate figures"]
```

The simulator maintains a record of outstanding purchase and sale
requests, known as an **order book**.

When compatible orders meet, the simulator executes a trade.
Orders offering better prices receive priority. When prices are equal,
the earlier order receives priority.

The program also keeps track of how much money each simulated strategy
has spent, how many shares it owns, and how the value of those shares
changes over time.

## Three ways to purchase 10,000 shares

Suppose an investor wants to purchase 10,000 shares of a company.
The investor can choose different ways to complete that purchase.

| Strategy | How it works | Potential trade-off |
|---|---|---|
| **Immediate** | Attempt to purchase all 10,000 shares at once. | Can consume available shares quickly and reach higher prices. |
| **TWAP** | Divide the purchase into smaller orders spread over time. | May reduce immediate pressure on available liquidity, but prices can change while waiting. |
| **POV** | Adjust the purchase size according to how actively other participants are trading. | Responds to market activity, but may leave part of the purchase unfinished. |

TWAP stands for **Time-Weighted Average Price**. POV stands for
**Percentage of Volume**.

RiskBook allows these strategies to be compared using matched simulated
market conditions so that differences in their behavior can be studied
systematically.

## What I discovered

### Finding 1 — Running out of money can produce very different outcomes

Imagine trying to purchase 10,000 shares of a company trading at
approximately $100 per share, with only $750,000 available.

I simulated this situation across 100 market scenarios for each
trading strategy.

| Trading approach | Average percentage purchased |
|---|---:|
| Purchase everything immediately | **0.00%** |
| Divide purchases into scheduled intervals | **66.68%** |
| Adjust purchases according to market activity | **66.46%** |

Every strategy eventually encountered a financial restriction in every
simulation.

However, the scheduled strategies successfully acquired approximately
two-thirds of the intended investment before their remaining cash became
insufficient. The immediate strategy acquired nothing.

This demonstrates why knowing that an order was rejected tells only
part of the story. The amount successfully purchased before rejection
also matters.

![How available cash affects the percentage of shares purchased and the frequency of rejected orders](docs/figures/risk-cash.png)

**How to read this figure:** Each row represents a different available
cash balance. The green panels show how much of the intended purchase
was completed. The blue panels show how frequently financial restrictions
prevented further trading.

[Explore the complete financial risk study](docs/pre-trade-risk-research.md)

### Finding 2 — A difference of one share can change the entire outcome

Consider a strategy that divides a 10,000-share purchase into 12
scheduled orders.

Because individual shares cannot be divided in this simulation,
some scheduled orders must contain 834 shares.

| Maximum permitted order size | Percentage completed by TWAP |
|---|---:|
| 833 shares | 0% |
| 834 shares | 100% |

Increasing the permitted order size by just one share changed the
strategy's completion rate from zero to 100% across the tested
market scenarios.

This experiment illustrates how a small numerical boundary in a
software system can have a substantial effect on its behavior.

[View the complete order-size experiment](docs/figures/risk-child-quantity.png)

### Finding 3 — The way an order is executed can affect its cost

In the unrestricted experiment, all three strategies purchased the
full 10,000 shares. Their average execution costs differed.

| Strategy | Average execution cost relative to the starting market price |
|---|---:|
| Immediate | 5.312 basis points |
| TWAP | 3.721 basis points |
| POV | 4.045 basis points |

A basis point is one hundredth of one percentage point.
For a purchase worth approximately $1 million, one basis point
corresponds to approximately $100.

The observed difference between Immediate and TWAP therefore
corresponds to roughly $159 per $1 million of intended trading value
under these simulated conditions.

I used matched comparisons and statistical confidence intervals to
investigate how consistent these differences were across simulations.

[View the statistical comparison](docs/figures/risk-paired.png)

All findings on this page come from controlled synthetic market
experiments. Actual financial markets can behave differently.

## Making the simulator faster

One of the largest engineering challenges I encountered was the
time required to process large simulations.

An early version of RiskBook took approximately 35 seconds to
process one million market events.

After profiling the program, I discovered that approximately 98.82%
of sampled processing time was spent searching for previously submitted
orders when participants wanted to cancel them.

### The problem

Imagine a library containing thousands of books. Every time someone
requests a particular book, you search through a shelf one book at
a time until you find it.

That approach becomes increasingly expensive as the collection grows.

### The solution

I redesigned the cancellation mechanism so the program could locate
an existing order directly through an index.

This is similar to maintaining a catalog that records the location
of each book.

The implementation uses stable linked-list iterators and indexed
order lookup while preserving the original order matching rules.

### The result

| Simulated market events | Original runtime | Optimized runtime | Speedup |
|---|---:|---:|---:|
| 10,000 | 0.004548 s | 0.002274 s | 2.00× |
| 100,000 | 0.105190 s | 0.032468 s | 3.24× |
| 500,000 | 5.125817 s | 0.425856 s | 12.04× |
| **1,000,000** | **34.839042 s** | **0.582801 s** | **59.78×** |

The optimization reduced median runtime by **98.33%** at one million
events on the benchmark computer.

I also verified that the recorded financial results matched across
all 30 paired benchmark runs.

![Performance benchmark showing how the optimized cancellation mechanism changes simulation runtime](docs/figures/performance_overview.png)

**How to read this figure:** The benchmark compares the original
and optimized implementations as the simulated workload grows.
The largest measured improvement occurs at one million events.

[Read the performance investigation](docs/cancellation-optimization.md)

## What I learned through this project

RiskBook gave me an opportunity to apply several academic subjects
to a single engineering and research problem.

| Subject | How I applied it |
|---|---|
| **Computer science** | Designed data structures and algorithms to organize orders, match trades, and improve computational performance. |
| **Mathematics** | Calculated weighted averages, financial returns, transaction costs, portfolio values, and changes in investment value. |
| **Statistics** | Used repeated experiments, matched comparisons, confidence intervals, and bootstrap resampling to evaluate results. |
| **Finance** | Investigated liquidity, trading costs, investment exposure, and financial risk restrictions. |
| **Software engineering** | Developed automated testing, continuous integration, performance benchmarks, and reproducible research workflows. |
| **Scientific communication** | Documented experimental methods, visualized findings, and explained the limitations of the simulation. |

One of the most important lessons was learning to separate a plausible
explanation from a measurable result. Performance improvements needed
benchmarks, financial calculations needed independent verification,
and research conclusions needed evidence from repeated experiments.

## How I verified the results

Financial software can produce convincing results even when a small
calculation or implementation error exists.

To investigate these risks, I developed automated checks covering
individual calculations, complete trading scenarios, and the
reproducibility of research experiments.

| Verification method | What it checks |
|---|---|
| 680 C++ automated tests | Trading behavior, order matching, financial calculations, and risk decisions. |
| 257 Python automated tests | Research data, statistical calculations, financial validation, and visualization behavior. |
| Memory safety testing | Detectable memory errors and undefined behavior during tested executions. |
| Independent financial validation | Whether exported trading results agree with separately calculated financial measurements. |
| Repeated experiments | Whether identical simulation inputs reproduce the same experimental results. |
| Continuous integration | Whether the project builds and passes automated verification on GitHub. |

The project contains **937 unique automated tests**.

During release verification, I ran the C++ tests in three different
build configurations and the complete Python regression suite,
resulting in **2,297 successful test executions**.

[Explore the testing methodology](#testing) ·
[View the verification workflow](.github/workflows/ci.yml) ·
[View the official release](https://github.com/myaqub28/riskbook-cpp-market-simulator/releases/tag/v1.0.0)

## Explore RiskBook

Readers can explore the project according to their interests.

| If you are interested in… | Start here |
|---|---|
| Understanding how financial exchanges work | [How a stock exchange works](#how-a-stock-exchange-works) |
| The experimental discoveries | [Research findings](#what-i-discovered) |
| Improving computer program performance | [Performance optimization](#making-the-simulator-faster) |
| The mathematics and research | [Technical reports](#technical-reports) |
| Financial risk management | [Pre-trade risk research](docs/pre-trade-risk-research.md) |
| Portfolio value and investment losses | [Portfolio accounting](docs/portfolio-accounting.md) |
| Software design and implementation | [Architecture](#architecture) |
| Algorithms and computational complexity | [Algorithmic complexity](#algorithmic-complexity) |
| Running the project yourself | [Getting started](#getting-started) |
| Software testing | [Testing](#testing) |
| Research assumptions | [Current limitations](#current-limitations) |

---

## Technical Overview

RiskBook is a C++20 market microstructure simulator for investigating
order matching, liquidity, algorithmic execution, transaction costs,
portfolio drawdown and pre-trade risk controls.

The simulator implements a single-asset continuous limit order book
with price-time priority, stochastic market events, partial execution,
indexed order cancellation, portfolio accounting and configurable
pre-trade risk enforcement.

The execution strategies include Immediate market execution,
Time-Weighted Average Price (TWAP) and Percentage of Volume (POV).

A reproducible quantitative research pipeline combines C++ simulation
with Python-based dataset validation, statistical inference and
financial visualization.

## Project Highlights

| Metric | Result |
|---|---:|
| Automated tests | 937 |
| C++ GoogleTest tests | 680 |
| GoogleTest suites | 43 |
| Python regression tests | 257 |
| Execution strategies | 3 |
| Largest performance benchmark | 1,000,000 events |
| Measured speedup at one million events | 59.78× |
| Median runtime reduction at one million events | 98.33% |
| Original paired execution simulations | 7,000 |
| Three-strategy research observations | 18,000 |
| Three-strategy experimental configurations | 60 |
| Matched seeds per configuration | 100 |
| Bootstrap resamples | 5,000–10,000 depending on study |
| Portfolio paths in the order-size study | 5,400 |
| Pre-trade risk observations | 14,400 |
| Pre-trade risk configurations | 48 |
| Pre-trade risk statistical summaries | 3,168 |
| Research figures | 90 |

Performance measurements were collected on a single hardware
configuration. Execution research uses synthetic market data
and controlled simulation assumptions.

Experimental totals include repeated configurations and reused
simulation seeds across complementary research studies.

## Technical Reports

| Report | Focus |
|---|---|
| [Order Cancellation Optimization](docs/cancellation-optimization.md) | Profiling, indexed cancellation, algorithmic complexity, and performance benchmarking |
| [Execution Strategy Analysis](docs/execution-strategy-analysis.md) | Immediate and TWAP execution, transaction costs, statistical inference, and liquidity sensitivity |
| [POV Execution Research](docs/pov-execution-research.md) | Volume participation, execution capacity, completion boundaries, and three-strategy sensitivity analysis |
| [Implementation Shortfall](docs/implementation-shortfall.md) | Partial fills, opportunity costs, matched comparisons and residual valuation |
| [Portfolio Accounting](docs/portfolio-accounting.md) | Cash, signed inventory, weighted average entry, P&L and report reconciliation |
| [Equity History and Drawdown](docs/equity-drawdown.md) | Portfolio paths, inventory exposure, sampling sensitivity and paired drawdown comparisons |
| [Pre-Trade Risk Controls](docs/pre-trade-risk.md) | Parent and child decisions, position limits, cash enforcement and accounting invariants |
| [Pre-Trade Risk Research](docs/pre-trade-risk-research.md) | Execution sensitivity, rejection outcomes, combined controls and matched statistical comparisons |

## Pre-trade risk and execution constraints

RiskBook evaluates proposed orders before they enter the matching
engine. Parent checks determine whether an execution schedule can
begin. Child checks use the current order book and the account state
resulting from earlier fills.

Configurable controls cover order quantity, projected notional,
position limits, gross exposure and available cash. Rejected
submissions preserve prior executions and leave the proposed order
out of the book.

The risk study compares Immediate, TWAP and POV across 48 configurations
and 100 matched simulation seeds, producing 14,400 observations.

### Selected experimental results

| Configuration | Immediate fill | TWAP fill | POV fill |
|---|---:|---:|---:|
| Unrestricted | 100.00% | 100.00% | 100.00% |
| Maximum child size of 833 shares | 0.00% | 0.00% | 0.00% |
| Maximum child size of 834 shares | 0.00% | 100.00% | 0.00% |
| Available cash of $750,000 | 0.00% | 66.68% | 66.46% |
| Gross exposure limit of $1,000,000 | 58.00% | 55.67% | 55.38% |
| Combined size, cash and gross limits | 0.00% | 38.67% | 13.54% |

A one-share increase in the child quantity limit changes TWAP's
completion rate from zero to 100% at the 833–834 share boundary.
The difference follows from distributing a 10,000-share order across
12 scheduled slices.

With $750,000 of available cash, every strategy encounters a child
rejection in every simulation. TWAP and POV still execute approximately
two-thirds of the requested quantity before rejection.

![Execution outcomes under combined pre-trade risk controls](docs/figures/risk-combined.png)

The analysis measures execution completeness, rejected submissions,
executed notional, transaction costs, implementation shortfall and
terminal portfolio P&L. Matched strategy differences include Student t
and percentile bootstrap confidence intervals.

These results describe the simulated market and selected experimental
configurations. Smaller terminal losses can reflect reduced exposure
when an order remains partially or entirely unfilled.

[Risk control design](docs/pre-trade-risk.md) ·
[Full research results and methodology](docs/pre-trade-risk-research.md) ·
[Matched shortfall comparisons](docs/figures/risk-paired.png)

## Portfolio risk during execution

How much does a portfolio fall from its previous peak while an order fills?
RiskBook replays each strategy in a separate account and measures drawdown
against that account’s running equity peak. The order-size study covers
nine sizes, both trading directions and 100 matched seeds per setting.

![Portfolio drawdown, final fills, sampling sensitivity and buy–sell differences](docs/figures/equity_overview.png)

For 10,000-share buys, all three strategies completed every order.
With one-second observations, TWAP's mean maximum drawdown was $538.76,
compared with $604.17 for POV and $746.18 for Immediate.

At 50,000 shares, POV filled only 31.3% of the requested buy quantity on
average. TWAP filled 100%. A lower drawdown can reflect less inventory
at risk. Sampling matters too. For 10,000-share buys, switching from
quarter-second to ten-second observations reduced TWAP's measured mean
maximum drawdown by $170.35 on the same simulated paths.

The [research report](docs/equity-drawdown.md) explains how partial fills
and missing valuations affect the [54 paired comparisons](docs/figures/equity_robustness.png).

## Implementation shortfall

**How much of the order did the strategy actually fill?** For 50,000-share
orders, POV recorded the lowest mean shortfall at 2.29 basis points (bps)
while filling 31.3% of the requested shares. TWAP filled 100% at 5.39 bps.
Adding a hypothetical 5 bps charge to the unfilled portion raised POV's
mean to 5.73 bps. TWAP had no shares left to charge.

![Shortfall, fill rates and strategy rankings under alternative residual costs](docs/figures/shortfall_overview.png)

The analysis reuses the five studies below. Of 18,000 buy-side observations,
13,475 orders completed and 17,982 had measurable shortfall. The remaining
18 lacked a terminal midpoint for valuing outstanding shares. All orders
contribute to fill rates.

At the 6.4% POV target, TWAP had slightly lower mean shortfall among the
49 pairs that both strategies completed. Across all 100 pairs, POV had
slightly lower mean shortfall. The sign change shows how selecting completed
orders can affect a comparison. It does not establish a general advantage.

[Read the methods, results and reproduction steps](docs/implementation-shortfall.md)

## Three-Strategy Execution Research

RiskBook evaluates Immediate, TWAP, and POV execution across
five experimental studies containing 18,000 strategy observations.

Each configuration uses 100 matched simulation seeds to
investigate execution cost, fill rate, completion probability,
and liquidity constraints.

### Baseline comparison

The baseline experiment evaluates a 10,000-share buy order
over a 120-second execution horizon with a background arrival
rate of 100 events per second.

![Three-strategy execution comparison](docs/figures/strategy_analysis_overview.png)

| Strategy | Mean execution cost | Mean cost (bps) | Completion |
|---|---:|---:|---:|
| Immediate | $531.18 | 5.31 | 100% |
| TWAP | $372.13 | 3.72 | 100% |
| POV | $404.49 | 4.04 | 100% |

TWAP achieved the lowest mean execution cost in the baseline
experiment.

POV reduced mean execution cost by approximately $126.69
relative to Immediate execution under the baseline conditions.

### Participation constraints

POV execution adapts cumulative order submission to observed
external trading volume.

For parent quantity $Q$, participation fraction $p$, and
cumulative external volume $V_t$, the cumulative target is

$$
C_t = \min(Q,\lfloor pV_t \rfloor)
$$

The participation boundary experiment evaluates 16 targets
between 6.0% and 7.5%.

![POV participation boundary analysis](docs/figures/boundary_analysis_overview.png)

| Target participation | Observed completion |
|---:|---:|
| 6.0% | 0% |
| 6.3% | 23% |
| 6.4% | 49% |
| 6.5% | 72% |
| 6.6% | 93% |
| 6.7% | 98% |
| 6.8% | 100% |

The lowest tested participation target achieving full observed
completion was 6.8%.

Realized external trading volume correctly classified completion
across all 1,600 POV observations in the boundary experiment.

### Order size sensitivity

The order size study evaluates nine parent quantities between
100 and 50,000 shares.

![Order size sensitivity](docs/figures/strategy_order_size_overview.png)

Key findings include:

- 2,500 shares was the first tested quantity where the 95%
  confidence interval for mean Immediate minus POV execution
  cost was entirely above zero.
- TWAP completed every tested parent quantity.
- At 25,000 shares, Immediate execution completed 91% of
  parent orders.
- At 50,000 shares, POV left approximately 34,365 shares
  unfilled on average under the 10% participation constraint.

### Market activity sensitivity

A two-dimensional parameter sweep evaluates five background
arrival rates and five execution durations.

![Market activity sensitivity](docs/figures/strategy_market_activity_overview.png)

| Strategy | Completed orders | Completion rate |
|---|---:|---:|
| Immediate | 1,500 / 2,500 | 60.00% |
| TWAP | 2,065 / 2,500 | 82.60% |
| POV | 600 / 2,500 | 24.00% |

POV reached its calculated executable capacity in all 2,500
market activity observations.

TWAP achieved lower execution costs than Immediate execution
in all 1,500 jointly completed comparisons.

### Statistical methodology

The research pipeline includes the following methods.

- Matched-seed simulation experiments.
- Independent CSV dataset validation.
- Paired execution cost comparisons.
- Student's t confidence intervals.
- Wilson confidence intervals.
- Bootstrap confidence intervals with 10,000 resamples.
- Exact binomial sign tests.
- Participation capacity diagnostics.
- Deterministic reproduction checks.

The original execution cost comparisons use completed orders. Fill rates,
completion probabilities, and unfilled quantities include all
applicable observations.

Results describe the simulated environment and remain subject
to its market assumptions.

[Read the complete three-strategy research report](docs/pov-execution-research.md)

[Reproduce the experiments](docs/pov-execution-research.md#12-reproducibility)

## Original Immediate and TWAP Research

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
- Percentage-of-volume (POV) scheduling
- Integer-safe participation target calculations
- Cumulative volume-based execution targets
- External traded volume accounting
- Participation-constrained child order sizing
- Retry handling for outstanding POV target quantities
- Realized external participation measurement
- Matched three-strategy execution experiments
- Integer-preserving order quantity distribution
- Configurable execution duration and slice count
- Scheduled market order submission
- Independent strategy simulation instances
- Arrival bid, ask, and midpoint recording
- Partial execution and completion tracking

### Portfolio Accounting

Each strategy can replay its fills into an independent single-asset account.
The ledger applies each price level, updates cash and signed inventory, and
values the resulting position at the terminal midpoint when available.
Only executed shares change the account. The shortfall analysis separately
values the opportunity cost of outstanding shares.

[See the C++ example and accounting rules](docs/portfolio-accounting.md#using-the-ledger)

### Equity History and Drawdown

- Record chronological snapshots with explicit valuation coverage
- Track absolute and relative drawdowns with independent peaks and troughs
- Measure observed recovery times and the age of unrecovered declines
- Reconcile replayed portfolio balances against execution reports

### Transaction Cost Analysis

- Volume-weighted average execution price
- Executed notional value
- Direction-adjusted execution costs
- Execution costs in dollars and basis points
- Paired execution savings
- Average fill rates and full completion rates
- Conditional comparisons for fully executed orders
- Implementation shortfall relative to the full parent order at arrival
- Signed opportunity costs on unfilled shares
- Matched comparisons under alternative terminal valuations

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

### Pre-Trade Risk Management

- Configurable parent and child order checks
- Maximum order quantity and projected notional
- Long and short position restrictions
- Gross exposure and cash buying-power enforcement
- Non-mutating execution previews
- Structured rejection reasons and decision measurements
- Preservation of earlier fills after risk rejection
- Portfolio reconciliation after execution
- Deterministic risk sensitivity experiments
- Independent financial and statistical validation

### Statistics and Validation

- Order flow and cancellation statistics
- Submitted and executed share volume
- Unfilled market order volume
- Runtime accounting consistency checks
- Processing throughput measurements
- 680 automated C++ tests across 43 GoogleTest suites
- 257 Python research regression tests
- Experimental dataset corruption detection
- Execution capacity and participation validation
- Deterministic statistical reproduction checks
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
- NumPy, SciPy and Matplotlib for research and visualization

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
| `riskbook_equity_export` | Sample account histories and export portfolio risk summaries |
| `riskbook_risk_export` | Export matched pre-trade risk experiments and financial outcomes |

### Three-Strategy Execution Experiments

The strategy experiment executable supports five experimental
modes for comparing Immediate, TWAP, and POV execution.

| Mode | Purpose |
|---|---|
| `baseline` | Baseline execution comparison |
| `participation` | POV participation sensitivity |
| `boundary` | Fine-grained completion boundary analysis |
| `order-size` | Parent order quantity sensitivity |
| `market-activity` | Arrival rate and execution duration sensitivity |

Generate a baseline experiment in the build directory.

```bash
./build-release/riskbook_strategy_experiments \
    build-release/strategy_baseline.csv \
    baseline
```

Generate the market activity sensitivity experiment.

```bash
./build-release/riskbook_strategy_experiments \
    build-release/strategy_market_activity.csv \
    market-activity
```

The executable accepts an output CSV path followed by an
optional experiment mode. The default mode is `baseline`.
Append `--shortfall` to any of the five modes to extend the standard
22-column export with a terminal midpoint, opportunity cost and total
shortfall. Both costs are reported in dollars and basis points.

```bash
./build-release/riskbook_strategy_experiments \
    build-release/shortfall_baseline.csv baseline --shortfall
```

[Complete experimental methodology and reproduction instructions](docs/pov-execution-research.md)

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

## Reproducing the Pre-Trade Risk Research

Use the Python research environment described above and run the following
commands from the repository root.

```bash
cmake -S . -B build-risk-release -DCMAKE_BUILD_TYPE=Release

cmake --build build-risk-release \
    --target riskbook_risk_export \
    --parallel 2

bash scripts/check_risk_ci.sh \
    ./build-risk-release/riskbook_risk_export
```

The verification script runs a smoke test and two independent full
experiments. Each experiment generates 14,400 observations, 3,168
statistical summaries and six figures.

It checks quantity conservation, rejection decisions, financial
accounting, statistical output structure and byte-for-byte repeatability
within the same environment. Temporary outputs are removed on exit.

To retain datasets and figures for inspection, follow the
[research reproduction instructions](docs/pre-trade-risk-research.md#reproduction).

## Reproducing the Portfolio Risk Research

From the repository root, activate a Python environment containing NumPy,
SciPy and Matplotlib. On Linux, build the exporter and run the study.

```bash
cmake -S . -B build-equity -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF
cmake --build build-equity --target riskbook_equity_export --parallel 2
bash scripts/reproduce_equity.sh ./build-equity/riskbook_equity_export
```

The script prints a fresh temporary directory containing validated CSVs,
eight figures in PNG and SVG formats, and a SHA-256 manifest. It leaves
tracked figures unchanged. See the [reproduction guide](docs/equity-drawdown.md#reproduce-the-figures)
for output locations and integrity checks.

## Reproducing the Execution Research

### Implementation Shortfall

[Generate both CSV formats, validate the financial calculations and reproduce the figures](docs/implementation-shortfall.md#reproduce-from-the-repository-root).
The workflow writes six statistical summaries and ten figures in PNG and SVG
under `build-clean-release/`.

### Three-Strategy Research

The Immediate, TWAP, and POV research pipeline includes
experimental dataset generation, independent validation,
statistical analysis, regression testing, and visualization.

[Complete reproduction instructions](docs/pov-execution-research.md#12-reproducibility)

### Original Execution Research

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

The original paired execution workflow includes 7,000
strategy simulations.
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
| `PovStrategy` | Integer-safe cumulative participation targets |
| `PovExecutor` | Volume-driven child order submission and execution tracking |
| `StrategyExecution` | Individual strategy execution information |
| `ExecutionReport` | Parent execution results and arrival prices |
| `ExecutionMetrics` | Execution costs, average prices, and fill calculations |
| `ExecutionComparison` | Paired strategy comparisons and savings |
| `ExecutionExperiment` | Reproducible execution experiment orchestration |
| `StrategyExperiment` | Matched Immediate, TWAP, and POV simulation experiments |
| `Portfolio` and `PortfolioLedger` | Account for executed trades and reject duplicate reports |
| `EquityObservation` and `EquityCurve` | Store timestamped portfolio valuations and track coverage |
| `DrawdownHistory` | Represent declines, troughs and recoveries |
| `PortfolioRisk` | Summarize drawdown and valuation coverage for one account |
| `RiskLimits` | Configure order, position, exposure and cash constraints |
| `RiskDecision` | Record approval or rejection with measured values and limits |
| `PreTradeRiskManager` | Evaluate proposed orders against configured risk controls |

### Execution Research Pipeline

```mermaid
flowchart TD
    A[Simulation configuration] --> B[Event generator]
    B --> C[Market simulator]
    C --> D[Limit order book]

    E[Parent order] --> F[Execution strategy]

    F --> G[Immediate execution]
    F --> H[TWAP scheduling]
    F --> Q[POV participation]

    G --> I[Strategy execution]
    H --> I
    Q --> I

    I --> C
    D --> R[External traded volume]
    R --> Q

    D --> J[Execution reports]
    J --> K[Execution metrics]
    K --> L[Matched experiment results]
    L --> M[CSV datasets]

    M --> N[Independent validation]
    N --> O[Statistical analysis]
    O --> P[Research visualizations]
```

Each matched experiment creates separate market simulator
instances using the same initial configuration and random seed.

Immediate execution submits the parent order at arrival.
TWAP distributes execution across predetermined intervals.
POV adapts cumulative execution targets to observed external
trading volume.

The Python research pipeline validates experimental observations,
calculates execution statistics, and generates reproducible
visualizations.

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

Run the C++ test suite.

```bash
ctest --test-dir build-release --output-on-failure
```

Run individual test suites.

```bash
./build-release/riskbook_tests --gtest_filter='OrderBookTest.*'
./build-release/riskbook_tests --gtest_filter='MarketSimulatorTest.*'
```

### Test Coverage

RiskBook contains 937 automated tests across the C++ simulation
engine and Python research infrastructure.

#### C++ test suites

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
| PovStrategy | 22 |
| PovExecutor | 18 |
| ParticipationAccounting | 8 |
| TwapExecutor | 14 |
| ExecutionMetrics | 26 |
| ExecutionComparison | 14 |
| ExecutionExperiment | 9 |
| StrategyExperiment | 20 |
| ImplementationShortfall | 24 |
| ShortfallIntegration | 7 |
| Portfolio | 32 |
| PortfolioSnapshot | 15 |
| PortfolioLedger | 17 |
| EquityObservation | 8 |
| EquityCurve | 8 |
| Drawdown | 24 |
| DrawdownValidation | 5 |
| PortfolioRisk | 8 |
| EquityReplay | 6 |
| EquityExperiment | 6 |
| OrderBookPreview | 12 |
| PreTradeRiskManager | 49 |
| PreviewReconciliation | 6 |
| RiskDecision | 6 |
| RiskEndToEnd | 6 |
| RiskExecutionSession | 10 |
| RiskExecutionSummary | 9 |
| RiskExperiment | 7 |
| RiskInteraction | 9 |
| RiskLimits | 11 |
| RiskPov | 9 |
| RiskStudies | 6 |
| RiskSubmission | 11 |
| RiskTwap | 10 |
| **Total** | **680** |

The C++ test suite covers order validation, FIFO priority,
partial fills, multi-level matching, indexed cancellation,
iterator lifetime, arithmetic boundaries, simulation
reproducibility, TWAP scheduling, POV participation constraints,
execution accounting, transaction cost calculations, pre-trade
risk decisions, execution previews and portfolio reconciliation.

#### Python regression tests

| Test category | Tests |
|---|---:|
| Market activity dataset validation | 32 |
| Market activity statistical analysis | 40 |
| Shortfall CSV export | 12 |
| Shortfall validation | 35 |
| Strategy shortfall statistics | 38 |
| Matched shortfall comparisons | 9 |
| Shortfall sensitivity | 8 |
| Completion selection | 7 |
| Residual benchmarks | 7 |
| Equity validation and analysis | 12 |
| Equity order-size experiments | 5 |
| Buy–sell comparisons | 7 |
| Sampling sensitivity | 6 |
| Inventory exposure | 8 |
| Drawdown robustness | 7 |
| Pre-trade risk validation | 8 |
| Pre-trade risk statistical analysis | 8 |
| Pre-trade risk visualization | 8 |
| **Total** | **257** |

The Python regression suite verifies experimental consistency,
deliberately corrupted datasets, matched observations,
participation capacity, statistical calculations, and CSV
exports.

Run the Python regression tests from the repository root after the Release
build. Use an activated research environment with the project dependencies
and the market activity datasets in `data/experiments/`.

```bash
RISKBOOK_STRATEGY_EXECUTABLE="$PWD/build-release/riskbook_strategy_experiments" \
python -m unittest discover \
    -s scripts \
    -p "test_*.py" \
    -v
```

### Continuous Integration

The GitHub Actions workflow is configured to:

1. Install build dependencies.
2. Configure a C++20 Release build.
3. Compile the simulation engine and applications.
4. Execute the GoogleTest suite.
5. Run the market simulator.
6. Generate experimental datasets in an isolated directory.
7. Independently validate execution research results.
8. Run Python research regression tests and statistical analysis.
9. Reproduce implementation shortfall and equity research.
10. Reproduce pre-trade risk experiments and verify deterministic outputs.
11. Check that tracked research datasets and figures remain unchanged.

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
- Completed-order execution costs can exclude liquidity-constrained outcomes
- Terminal midpoints may be missing or unavailable as executable prices
- Residual cost scenarios hold fills fixed and omit forced liquidation impact
- Pre-trade risk experiments use single-asset buy orders and separate accounts
- Risk sensitivity results depend on the selected thresholds and market model

The execution cost studies focus on buy orders. The portfolio order-size
study includes buys and sells. Missing marks and time between observations
can hide declines, and incomplete fills change the exposure being compared.

Detailed methodological limitations are discussed in the
[execution strategy analysis](docs/execution-strategy-analysis.md).

## Roadmap

### Execution and Transaction Costs

- Model the cost of executing residual shares after the deadline
- Execution timing and completion time diagnostics
- Adaptive execution strategies

### Portfolio Accounting and Risk

- Concurrent order reservations and shared account limits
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
algorithms, transaction costs, portfolio accounting and risk controls.

The simulator does not connect to live exchanges or execute
real financial transactions.

All reported financial results originate from synthetic
market simulations.
