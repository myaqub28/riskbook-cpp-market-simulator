# Execution Strategy Research

## Immediate, TWAP and Percentage-of-Volume Execution

## Abstract

This study investigates how execution strategy, participation rate,
parent order size and market activity affect transaction costs and
execution completeness within RiskBook, a limit order book simulator
implemented in C++20.

Three execution strategies are evaluated under matched simulation
conditions. Immediate execution submits the entire parent order at
arrival, Time-Weighted Average Price (TWAP) distributes execution
across predetermined intervals, and Percentage-of-Volume (POV)
execution adapts order submission to observed external trading volume.

The experimental framework contains 18,000 strategy observations
across five studies, including repeated baseline configurations.
Each configuration uses 100 matched simulation seeds.

The results identify a volume-dependent completion boundary for POV,
an order-size-dependent execution cost crossover between Immediate
and POV execution, and a relationship between market activity,
execution duration and available liquidity.

TWAP achieved the lowest mean execution cost in the baseline
experiment. POV reduced execution costs relative to Immediate
execution at larger comparable order sizes while introducing
completion risk under restrictive participation constraints.

All findings are conditional on the simulated market structure
and experimental parameters.

## 1. Research objectives

The investigation addresses five questions.

1. How do execution costs differ between Immediate, TWAP and POV
   execution under identical initial market conditions?
2. How does the target participation rate influence POV execution
   cost and completion probability?
3. Can realized external trading volume explain the observed
   completion boundary?
4. How does parent order size affect transaction costs and
   execution capacity?
5. How do market event arrival rates and execution durations
   jointly influence strategy performance?

The analysis evaluates execution cost alongside fill rate,
completion probability, execution fragmentation and unfilled
quantity.

## 2. Experimental design

### 2.1 Baseline configuration

| Parameter | Value |
|---|---:|
| Parent order quantity | 10,000 shares |
| Order side | Buy |
| Reference price | $100 |
| Market warmup | 60 seconds |
| Execution duration | 120 seconds |
| Background event arrival rate | 100 events/second |
| TWAP slices | 12 |
| POV observation intervals | 12 |
| Target POV participation | 10% |
| Matched simulation seeds | 100 |

Each strategy is evaluated using a separate simulation initialized
with the corresponding seed and market configuration.

Matching seeds controls variation in initial market conditions.
Subsequent order book states may diverge as execution strategies
interact with available liquidity.

### 2.2 Experimental coverage

| Study | Configurations | Strategy observations |
|---|---:|---:|
| Baseline comparison | 1 | 300 |
| Participation sensitivity | 9 | 2,700 |
| Participation boundary | 16 | 4,800 |
| Order size sensitivity | 9 | 2,700 |
| Market activity sensitivity | 25 | 7,500 |
| Total | 60 | 18,000 |

The observation count includes configurations repeated across
different studies. Reused seeds and repeated configurations are
accounted for when interpreting the results.

## 3. Execution strategies

### 3.1 Immediate execution

Immediate execution submits the parent order at the beginning of
the execution window.

The strategy consumes available opposing liquidity immediately.
Any quantity exceeding available executable liquidity remains
unfilled.

Execution outcomes therefore depend strongly on the order book
state at arrival.

### 3.2 Time-Weighted Average Price

TWAP distributes the parent quantity across a predetermined
number of execution intervals.

For parent quantity $Q$ and $N$ execution slices, the ideal
quantity per slice is

$$
q = \frac{Q}{N}
$$

Integer allocation preserves the requested parent quantity.

With execution duration $T$, the scheduled submission times are

$$
t_i = \frac{iT}{N},
\qquad i = 0, \ldots, N-1
$$

Distributing execution over time allows background market
activity to replenish available order book liquidity between
submissions.

### 3.3 Percentage-of-Volume execution

POV determines its cumulative execution target using observed
external traded volume.

Let

- $Q$ denote the parent order quantity.
- $V_t$ denote cumulative external traded volume.
- $p$ denote the target participation fraction.
- $X_t$ denote cumulative executed strategy quantity.

The cumulative target is

$$
C_t = \min(Q,\lfloor pV_t \rfloor)
$$

At each observation, the strategy calculates the outstanding
quantity required to reach the cumulative target.

$$
q_t = \max(0,C_t-X_t)
$$

The strategy accounts for previously executed shares when
calculating subsequent child orders. Unfilled target quantity
can be retried during later observations.

Participation is represented in integer basis points in the
C++ implementation.

$$
C_t =
\min\left(
Q,
\left\lfloor
\frac{V_t p_{\mathrm{bps}}}{10000}
\right\rfloor
\right)
$$

The implementation uses overflow-safe integer arithmetic to
preserve quantity constraints.

### 3.4 External volume accounting

External trading volume excludes trades generated by the
execution strategy itself.

The measurement window begins after market warmup and covers
the entire execution horizon.

Realized external participation is defined as

$$
P_{\mathrm{realized}} =
\frac{X_T}{V_T}
$$

This definition uses external traded volume as the denominator.
It differs from participation measures that include the
strategy's own executed quantity in total market volume.

Under this definition, unconstrained execution strategies can
exceed 100% realized external participation in low-volume
environments.

## 4. Evaluation methodology

### 4.1 Execution cost

For a buy order, execution cost relative to the arrival midpoint
is calculated using the executed quantity and volume-weighted
average execution price.

$$
C_{\mathrm{USD}} =
X_T(\bar{P}_{\mathrm{execution}}-M_0)
$$

where $M_0$ is the arrival midpoint.

Execution cost in basis points is

$$
C_{\mathrm{bps}} =
10000
\frac{\bar{P}_{\mathrm{execution}}-M_0}{M_0}
$$

Lower execution cost indicates more favorable execution
relative to the arrival benchmark.

Reported strategy cost summaries include fully completed
parent orders only.

### 4.2 Fill rate

Fill rate measures the fraction of requested shares executed.

$$
F = \frac{X_T}{Q}
$$

All parent orders contribute to fill rate statistics,
including incomplete executions.

### 4.3 Completion probability

The empirical completion probability is

$$
\hat{P}_{\mathrm{complete}} =
\frac{1}{n}
\sum_{i=1}^{n}
\mathbf{1}(X_{T,i}=Q)
$$

A partially filled order contributes to mean fill rate but does
not count as a completed parent order.

### 4.4 Unfilled quantity

Residual parent order quantity is

$$
U = Q-X_T
$$

This metric quantifies outstanding execution requirements
at the end of the execution window.

### 4.5 Paired execution savings

For strategies $A$ and $B$, paired savings are calculated using
matched simulation seeds.

$$
S_i = C_{A,i}-C_{B,i}
$$

Positive savings favor strategy $B$. Negative savings favor
strategy $A$.

Only observations in which both strategies fully complete
the requested parent order contribute to paired execution
cost comparisons.

### 4.6 Statistical inference

The research pipeline reports the following statistics where
sufficient observations are available.

- Arithmetic mean and median.
- Sample standard deviation.
- Fifth and ninety-fifth percentiles.
- 95% Student's t confidence intervals.
- 95% bootstrap confidence intervals for paired savings.
- 95% Wilson confidence intervals for completion and win rates.
- Exact two-sided binomial sign tests.
- Pearson correlation between matched execution costs.

Paired bootstrap calculations use 10,000 resamples with a fixed
random seed of 42.

The sign test excludes tied observations.

Confidence intervals describe uncertainty within individual
experimental configurations. Comparisons across the parameter
grid are exploratory and have no multiple-testing adjustment.

Configurations without completed orders retain missing cost
statistics. Configurations without jointly completed orders
retain missing paired comparison statistics.

## 5. Baseline execution comparison

![Baseline strategy comparison](figures/strategy_analysis_overview.png)

All three strategies completed the 10,000-share parent order
in all 100 baseline experiments.

| Strategy | Mean cost (USD) | Mean cost (bps) | Completion |
|---|---:|---:|---:|
| Immediate | $531.18 | 5.31 | 100% |
| TWAP | $372.13 | 3.72 | 100% |
| POV | $404.49 | 4.04 | 100% |

TWAP achieved the lowest mean transaction cost, followed by
POV and Immediate execution.

TWAP reduced mean execution cost by approximately $159.04
relative to Immediate execution. POV reduced mean cost by
approximately $126.69.

TWAP also achieved a mean cost advantage of approximately
$32.35 relative to POV.

The baseline results demonstrate that execution scheduling
affects transaction costs even when all strategies complete
the same requested quantity.

## 6. Participation sensitivity

![Participation sensitivity](figures/participation_analysis_overview.png)

The participation sensitivity experiment evaluates nine target
rates while holding the parent quantity, execution horizon and
baseline market parameters constant.

| Target POV participation | Mean fill rate | Completion |
|---:|---:|---:|
| 1.0% | 15.63% | 0% |
| 2.5% | 39.08% | 0% |
| 5.0% | 78.17% | 0% |
| 6.0% | 93.81% | 0% |
| 6.5% | 99.71% | 72% |
| 7.5% | 100.00% | 100% |
| 10.0% | 100.00% | 100% |
| 15.0% | 100.00% | 100% |
| 25.0% | 100.00% | 100% |

At 6.5% participation, POV executed approximately 99.71% of
requested shares on average while fully completing 72 of
100 orders.

The distinction between fill rate and completion probability
becomes particularly important near the participation boundary.

### 6.1 Conditional execution cost

| Target | Comparable pairs | Mean TWAP minus POV cost | POV win rate |
|---:|---:|---:|---:|
| 6.5% | 72 | −$1.09 | 50% |
| 7.5% | 100 | −$11.85 | 7% |
| 10.0% | 100 | −$32.35 | 0% |
| 15.0% | 100 | −$58.94 | 0% |
| 25.0% | 100 | −$88.11 | 0% |

At 6.5% participation, the 95% Student's t confidence interval
for mean paired savings extends from approximately −$2.83
to $0.65.

The interval includes zero. The experiment therefore provides
insufficient evidence of a directional difference in mean
paired costs at this target.

The comparison is conditional on the 72 jointly completed
orders.

Increasing participation beyond the observed completion
boundary produced progressively higher mean POV execution
costs relative to TWAP.

## 7. Participation boundary analysis

![POV participation boundary](figures/boundary_analysis_overview.png)

A finer parameter sweep evaluates participation targets from
6.0% through 7.5% in increments of 0.1 percentage points.

The study contains 1,600 POV observations and 4,800 total
strategy observations.

### 7.1 Completion transition

| Target participation | Observed completion |
|---:|---:|
| 6.0% | 0% |
| 6.1% | 2% |
| 6.2% | 10% |
| 6.3% | 23% |
| 6.4% | 49% |
| 6.5% | 72% |
| 6.6% | 93% |
| 6.7% | 98% |
| 6.8% | 100% |

All tested targets from 6.8% through 7.5% completed every
parent order in the sample.

The minimum tested target achieving 100% observed completion
was 6.8%.

| Required observed completion | Minimum tested target |
|---:|---:|
| 50% | 6.5% |
| 90% | 6.6% |
| 95% | 6.7% |
| 99% | 6.8% |
| 100% | 6.8% |

Observed completion across 100 trials does not guarantee
future completion.

### 7.2 External volume requirements

The minimum external traded volume required to permit
completion under a fixed participation constraint is

$$
V_{\min} =
\left\lceil\frac{Q}{p}\right\rceil
$$

For a 10,000-share parent order:

| Participation target | Required external volume |
|---:|---:|
| 6.0% | 166,667 |
| 6.4% | 156,250 |
| 6.5% | 153,847 |
| 6.8% | 147,059 |
| 10.0% | 100,000 |

Applying this threshold to realized external volume correctly
classified completion for all 1,600 POV observations in the
boundary experiment.

This result provides an ex-post explanation of the observed
completion boundary.

Realized external volume becomes available during execution.
A prospective completion forecast would require an independent
estimate of future market volume.

### 7.3 Execution cost and completion

At the 6.8% target, POV achieved full observed completion
while costing approximately $2.96 more than TWAP on average.

Increasing the target further maintained full observed
completion while increasing the mean conditional execution
cost difference.

The experiment identifies a completion-constrained trade-off
within the tested simulation environment.

## 8. Order size sensitivity

![Order size sensitivity](figures/strategy_order_size_overview.png)

The order size experiment evaluates nine parent quantities
from 100 to 50,000 shares.

POV participation remains fixed at 10%.

### 8.1 Execution cost scaling

Mean execution costs among completed orders are reported in
basis points.

| Shares | Immediate | TWAP | POV |
|---:|---:|---:|---:|
| 100 | 2.28 | 1.70 | 2.45 |
| 250 | 2.83 | 1.77 | 2.97 |
| 500 | 3.28 | 1.89 | 3.34 |
| 1,000 | 3.70 | 2.12 | 3.72 |
| 2,500 | 4.26 | 2.69 | 3.90 |
| 5,000 | 4.67 | 3.19 | 4.00 |
| 10,000 | 5.31 | 3.72 | 4.04 |
| 25,000 | 6.96 | 4.51 | N/A |
| 50,000 | N/A | 5.39 | N/A |

Immediate execution costs increase materially with parent
order size.

POV execution costs increase more gradually through the
largest quantity completed under the tested participation
constraint.

TWAP achieved the lowest mean cost at every quantity with
comparable completed observations.

### 8.2 Immediate and POV crossover

![Immediate and POV crossover](figures/strategy_order_size_crossover.png)

At quantities through 1,000 shares, the 95% confidence
intervals for mean Immediate minus POV cost include zero.

At 2,500 shares, the mean paired savings reach approximately
0.36 basis points, with the confidence interval entirely
above zero.

This is the first tested quantity at which the paired
confidence interval favors POV over Immediate execution.

The crossover is bounded by the tested order sizes.
Additional experiments would be required to locate a more
precise transition.

### 8.3 Completion constraints

| Shares | Immediate | TWAP | POV |
|---:|---:|---:|---:|
| 100–10,000 | 100% | 100% | 100% |
| 25,000 | 91% | 100% | 0% |
| 50,000 | 0% | 100% | 0% |

At 50,000 shares, Immediate execution left approximately
21,928 shares unfilled on average. POV left approximately
34,365 shares unfilled.

TWAP completed every tested parent quantity.

![Unfilled quantity](figures/strategy_order_size_unfilled.png)

The 10% participation constraint limited POV execution to
approximately 15,635 shares on average for the two largest
parent quantities.

The observed limit is consistent with available external
volume during the execution window.

## 9. Market activity sensitivity

![Market activity overview](figures/strategy_market_activity_overview.png)

The market activity experiment jointly varies the background
event arrival rate and execution duration.

| Parameter | Tested values |
|---|---|
| Arrival rate (events/second) | 10, 25, 50, 100, 200 |
| Execution duration (seconds) | 15, 30, 60, 120, 240 |
| Parent quantity | 10,000 shares |
| POV participation | 10% |
| Matched seeds per configuration | 100 |

The resulting parameter grid contains 25 configurations,
2,500 matched scenarios and 7,500 strategy observations.

### 9.1 Completion probability

![Market activity completion](figures/strategy_market_activity_completion.png)

| Strategy | Completed orders | Observed completion |
|---|---:|---:|
| Immediate | 1,500/2,500 | 60.00% |
| TWAP | 2,065/2,500 | 82.60% |
| POV | 600/2,500 | 24.00% |

Immediate execution completed all tested orders at arrival
rates of 50 events per second and above. Completion remained
unchanged across execution durations.

TWAP benefited from additional execution time under lower
market activity.

At 10 events per second, TWAP completion increased from
0% at 60 seconds to 51% at 120 seconds and 100% at
240 seconds.

POV achieved full observed completion in six configurations.

### 9.2 Partial execution

![Market activity fill rates](figures/strategy_market_activity_fill_rate.png)

At 10 events per second and a 120-second execution duration,
TWAP achieved a mean fill rate of approximately 96.9% while
completing 51% of parent orders.

This difference demonstrates that completion probability
and mean fill rate capture distinct aspects of execution risk.

![Market activity unfilled shares](figures/strategy_market_activity_unfilled.png)

### 9.3 Execution cost

![Market activity execution costs](figures/strategy_market_activity_cost.png)

Conditional execution costs vary with both arrival rate and
execution duration.

At 50 events per second, increasing execution duration from
15 to 240 seconds reduced mean TWAP execution cost from
approximately 5.37 to 3.83 basis points.

Immediate execution remained near 6.54 basis points across
the same durations.

At 200 events per second, POV execution cost increased from
approximately 4.01 basis points at 60 seconds to 4.50 basis
points at 240 seconds.

![Execution duration sensitivity](figures/strategy_market_activity_duration.png)

These results indicate that extending the available execution
horizon can affect strategies differently.

Some configurations contain different sets of completed orders.
Conditional cost differences should therefore be interpreted
alongside completion probabilities.

### 9.4 Paired strategy comparisons

![Market activity paired savings](figures/strategy_market_activity_paired_savings.png)

| Comparison | Comparable pairs | Alternative wins |
|---|---:|---:|
| Immediate vs TWAP | 1,500 | 1,500 |
| Immediate vs POV | 600 | 590 |
| TWAP vs POV | 600 | 3 |

TWAP achieved lower execution cost than Immediate execution
in all 1,500 jointly completed observations.

POV achieved lower execution cost than Immediate execution
in 590 of 600 comparable observations.

TWAP achieved the lower mean execution cost in every
configuration where TWAP and POV were jointly comparable.

These pooled counts summarize the experimental grid.
Statistical inference is conducted within configurations
because simulation seeds are reused across configurations.

### 9.5 Expected market activity

For background event arrival rate $\lambda$ and execution
duration $T$, expected background event count is

$$
E[N(T)] = \lambda T
$$

![Expected market activity](figures/strategy_market_activity_expected_events.png)

Different combinations of arrival rate and execution duration
can produce identical expected event counts.

| Arrival rate | Duration | Expected events | Immediate minus TWAP (bps) |
|---:|---:|---:|---:|
| 50 | 240s | 12,000 | 2.7091 |
| 100 | 120s | 12,000 | 1.5904 |
| 200 | 60s | 12,000 | 1.1066 |

The observed cost differences show that equal expected event
counts can correspond to materially different execution
outcomes.

The fixed warmup duration also allows arrival rate to influence
the initial order book state.

### 9.6 POV capacity diagnostics

![POV execution capacity](figures/strategy_market_activity_capacity.png)

At 10% participation, completing a 10,000-share parent order
requires at least 100,000 shares of external trading volume.

Across all 2,500 POV observations:

- Every observation reached its calculated executable capacity.
- The mean gap between executable capacity and executed quantity
  was zero.
- Realized volume classified completion with zero mismatches.

Every tested configuration with at least 12,000 expected
background events achieved full observed POV completion.
Configurations with 6,000 or fewer expected events achieved
zero observed POV completion.

The experiment leaves the intermediate expected event range
unresolved.

## 10. Limitations

### 10.1 Simulated market structure

The experiments use synthetic market activity.

Results depend on the simulator's order arrival process,
liquidity distribution, matching rules and background order
behavior.

The numerical results have not been calibrated against
historical exchange data.

### 10.2 Conditional execution costs

Execution cost comparisons include completed orders only.

Strategies with lower completion rates may therefore have
different conditional cost distributions.

The current analysis does not assign an economic opportunity
cost to outstanding shares.

### 10.3 Participation constraints

The POV implementation uses external trading volume and
discrete observation intervals.

Different participation definitions, observation frequencies,
execution schedules or liquidity conditions may produce
different results.

### 10.4 Statistical scope

Each configuration contains 100 matched simulation seeds.

Observed completion rates and strategy rankings remain
subject to sampling uncertainty.

Repeated seeds across configurations introduce dependence
between experimental results.

### 10.5 Execution timing

The current studies evaluate aggregate execution outcomes.

Additional measurements of child order timestamps, completion
times and evolving order book liquidity would help explain
the mechanisms underlying observed cost differences.

## 11. Future work

This section reflects the research directions identified when
the original POV study was completed.

Subsequent development added
[implementation shortfall and opportunity cost measurement](implementation-shortfall.md),
[mark-to-market portfolio accounting](portfolio-accounting.md),
[equity and drawdown analysis](equity-drawdown.md), and
[pre-trade risk management](pre-trade-risk-research.md).

Additional research directions identified in the original study
included the following areas.

- Execution-level and portfolio-level P&L attribution.
- Value at Risk and Expected Shortfall.
- Historical market data calibration.
- Interactive execution and risk visualization.

## 12. Reproducibility

### 12.1 Software requirements

The experimental pipeline uses:

- C++20
- CMake
- Ninja
- GoogleTest
- Python 3
- NumPy
- SciPy
- Matplotlib

Python dependency versions are maintained in
[`benchmarks/requirements.txt`](../benchmarks/requirements.txt).

All commands below are executed from the repository root.

### 12.2 Build the simulation engine

Configure a Release build with automated testing enabled.

```bash
cmake -S . -B build-release -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DBUILD_TESTING=ON
```

Build the project.

```bash
cmake --build build-release --parallel 4
```

Run the C++ test suite.

```bash
ctest --test-dir build-release \
    --output-on-failure \
    --no-tests=error
```

### 12.3 Configure the Python environment

```bash
python3 -m venv .venv
source .venv/bin/activate
python -m pip install -r benchmarks/requirements.txt
```

### 12.4 Generate experimental datasets

Create the experiment output directory.

```bash
mkdir -p data/experiments
```

The experiment generator accepts an output path and an
experimental mode.

| Mode | Configurations | Data rows |
|---|---:|---:|
| `baseline` | 1 | 300 |
| `participation` | 9 | 2,700 |
| `boundary` | 16 | 4,800 |
| `order-size` | 9 | 2,700 |
| `market-activity` | 25 | 7,500 |

The following commands regenerate the corresponding CSV files
and replace any existing files at the specified paths.

```bash
./build-release/riskbook_strategy_experiments \
    data/experiments/strategy_baseline.csv \
    baseline

./build-release/riskbook_strategy_experiments \
    data/experiments/strategy_participation.csv \
    participation

./build-release/riskbook_strategy_experiments \
    data/experiments/strategy_participation_boundary.csv \
    boundary

./build-release/riskbook_strategy_experiments \
    data/experiments/strategy_order_size.csv \
    order-size

./build-release/riskbook_strategy_experiments \
    data/experiments/strategy_market_activity.csv \
    market-activity
```

The validation pipeline also uses reference datasets from
the original execution experiments. These datasets are
included in the repository.

Instructions for regenerating the original reference datasets
are available in the
[execution strategy analysis](execution-strategy-analysis.md).

### 12.5 Validate experimental observations

```bash
python scripts/validate_strategy_experiments.py \
    data/experiments/strategy_baseline.csv

python scripts/validate_strategy_participation.py \
    data/experiments/strategy_participation.csv \
    data/experiments/strategy_baseline.csv

python scripts/validate_participation_boundary.py \
    data/experiments/strategy_participation_boundary.csv \
    data/experiments/strategy_participation.csv \
    data/experiments/strategy_baseline.csv

python scripts/validate_strategy_order_size.py

python scripts/validate_strategy_market_activity.py
```

Validation covers dataset structure, experiment coverage,
matched simulation seeds, quantity conservation, completion
accounting, execution cost consistency and participation
constraints.

The validators also check applicable configurations against
previous experimental datasets.

### 12.6 Generate statistical summaries

```bash
python scripts/analyze_strategy_experiments.py \
    data/experiments/strategy_baseline.csv \
    data/experiments/analysis

python scripts/analyze_strategy_participation.py \
    data/experiments/strategy_participation.csv \
    data/experiments/strategy_baseline.csv \
    data/experiments/participation_analysis

python scripts/analyze_participation_boundary.py \
    data/experiments/strategy_participation_boundary.csv \
    data/experiments/strategy_participation.csv \
    data/experiments/strategy_baseline.csv \
    data/experiments/boundary_analysis

python scripts/analyze_strategy_order_size.py

python scripts/analyze_strategy_market_activity.py
```

The analysis scripts generate strategy-level statistics,
paired execution comparisons and study-specific diagnostics.

### 12.7 Generate research figures

```bash
export MPLBACKEND=Agg

python scripts/plot_strategy_experiments.py
python scripts/plot_strategy_participation.py
python scripts/plot_participation_boundary.py
python scripts/plot_strategy_order_size.py
python scripts/plot_strategy_market_activity.py
```

Figures are exported in PNG and SVG formats to
[`docs/figures`](figures/).

PNG files support direct presentation and documentation.
SVG files provide scalable vector representations.

### 12.8 Run Python regression tests

```bash
python -m unittest discover \
    -s scripts \
    -p "test_*market_activity.py" \
    -v
```

The market activity regression suite contains 72 tests.

| Test category | Tests |
|---|---:|
| Experimental dataset validation | 32 |
| Statistical analysis | 40 |
| Total | 72 |

The tests cover valid experimental outputs, deliberately
corrupted datasets, matched observations, participation
capacity, statistical accounting and CSV exports.

### 12.9 Verify deterministic reproduction

The experimental generator uses fixed simulation seeds.
Paired bootstrap calculations use a fixed resampling seed.

The following example verifies repeatability of the market
activity experiment without replacing the tracked dataset.

```bash
./build-release/riskbook_strategy_experiments \
    build-release/strategy_market_activity_repeat.csv \
    market-activity
```

```bash
cmp \
    data/experiments/strategy_market_activity.csv \
    build-release/strategy_market_activity_repeat.csv
```

Checksums can also be inspected directly.

```bash
sha256sum \
    data/experiments/strategy_market_activity.csv \
    build-release/strategy_market_activity_repeat.csv
```

Within the development environment, repeated market activity
experiments produced identical raw CSV files, statistical
summaries and visualization exports.

Exact byte-level reproducibility across different operating
systems, compilers, standard library implementations and
plotting environments is not guaranteed.

### 12.10 Research artifacts

| Dataset | Observations |
|---|---:|
| [Baseline](../data/experiments/strategy_baseline.csv) | 300 |
| [Participation sensitivity](../data/experiments/strategy_participation.csv) | 2,700 |
| [Participation boundary](../data/experiments/strategy_participation_boundary.csv) | 4,800 |
| [Order size sensitivity](../data/experiments/strategy_order_size.csv) | 2,700 |
| [Market activity sensitivity](../data/experiments/strategy_market_activity.csv) | 7,500 |

The complete research pipeline is implemented through the
[C++ experiment generator](../app/run_strategy_experiments.cpp)
and the [Python research scripts](../scripts/).

## 13. Conclusion

The experiments demonstrate that execution strategy selection
depends on execution cost, requested quantity, available
liquidity and completion requirements.

TWAP achieved the lowest baseline mean execution cost and
the highest aggregate completion rate across the market
activity grid.

POV reduced execution costs relative to Immediate execution
at larger comparable order sizes, while its participation
constraint introduced substantial completion risk under
limited external trading volume.

The observed results motivate evaluating execution quality
through both realized transaction costs and the economic
consequences of incomplete execution.