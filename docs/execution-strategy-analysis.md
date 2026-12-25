# Execution Strategy Analysis in a Simulated Limit Order Book

**Muhammad Ikhlas Yaqub**

*RiskBook | Computational Market Microstructure Research*

## Abstract

This study investigates how order size, market activity, and
execution duration influence transaction costs and order completion
in a simulated limit order book.

A discrete-event market simulator implemented in C++20 compares
immediate market execution with a time-weighted average price
(TWAP) execution schedule. Both strategies operate within a
price-time-priority matching engine supporting partial fills,
order cancellations, and multiple price levels.

The baseline experiment evaluates 100 paired simulations of a
10,000-share buy order. Immediate execution produces a mean
execution cost of $531.18, compared with $372.13 for TWAP.
Mean paired execution savings are $159.04, equivalent to
approximately 1.59 basis points.

A 95% Student's t confidence interval for mean savings ranges
from $151.99 to $166.10. A percentile bootstrap using 10,000
resamples produces a similar interval of $151.98 to $165.98.

Additional sensitivity experiments examine nine parent order
sizes and 25 combinations of market activity and execution
duration. Across the three studies, 7,000 strategy simulations
were conducted, including repeated baseline configurations
used for reproducibility checks.

The results demonstrate that execution outcomes depend on
available liquidity, order size, and the time available for
liquidity replenishment within the simulated market.

All findings are conditional on the synthetic order-flow model
and its assumptions. Generalization to real financial markets
requires further empirical validation.

## 1. Research Questions

The study addresses four research questions.

1. How does splitting a parent order into equally timed market
   orders affect execution costs relative to immediate execution?

2. How does parent order quantity influence execution costs,
   fill rates, and the relative performance of TWAP?

3. How do background market activity and execution duration
   interact to determine the probability of completing an order?

4. How consistent are observed execution cost differences
   across independently seeded market simulations?

The primary outcome is the paired difference in execution
cost between immediate execution and TWAP.

Secondary outcomes include average fill rate, full order
completion rate, execution savings in basis points, and the
proportion of comparable experiments in which TWAP achieves
a lower execution cost.

## 2. Market Simulation Methodology

### 2.1 Limit Order Book

RiskBook models a continuous double-auction market for a
single synthetic financial instrument.

The order book maintains separate collections of resting
buy and sell orders. Buy orders are prioritized from highest
to lowest price, while sell orders are prioritized from lowest
to highest price.

Orders resting at the same price are processed according to
first-in, first-out (FIFO) priority.

Incoming marketable orders execute against the best available
opposing price level. If the requested quantity exceeds the
available quantity at that level, execution continues across
additional eligible price levels.

The matching engine supports:

- Limit orders
- Market orders
- Partial and complete fills
- Order cancellation
- Multi-level execution
- Price-time priority

Prices are represented using signed 64-bit integers with a
one-cent tick size. Quantities are represented as discrete
whole shares.

Integer-based price representation avoids floating-point
rounding errors during price comparisons.

The matching engine uses ordered price-level containers and
an active order index containing stable linked-list iterators.
This allows direct removal of resting orders from their
price-level queues.

Additional implementation details and performance benchmarks
are available in the
[cancellation optimization report](cancellation-optimization.md).

### 2.2 Synthetic Order Flow

Background market activity is generated through a stochastic
discrete-event process.

The baseline market configuration uses the following parameters.

| Parameter | Value |
|---|---:|
| Reference price | $100.00 |
| Tick size | $0.01 |
| Minimum order quantity | 1 share |
| Maximum order quantity | 100 shares |
| Maximum limit price offset | 10 ticks |
| Limit order probability | 60% |
| Market order probability | 25% |
| Cancellation probability | 15% |
| Buy probability | 50% |
| Sell probability | 50% |
| Mean background arrival rate | 100 events/second |

Buy and sell probabilities apply to newly generated orders.

Background order quantities are sampled from a discrete
uniform distribution over the integers from 1 through 100.

Limit order prices are generated using a uniformly sampled
integer offset between zero and ten ticks.

For a reference price $P_0$ and a price offset $\delta$
expressed in the same units, generated limit prices follow

$$
P_{\text{buy}} = P_0 - \delta
$$

$$
P_{\text{sell}} = P_0 + \delta
$$

Under the baseline configuration, generated buy limit prices
range from $99.90 to $100.00, while generated sell limit
prices range from $100.00 to $100.10.

The reference price remains fixed throughout each simulation.
This assumption provides a controlled environment for studying
liquidity consumption and replenishment, while limiting the
model's representation of directional price movements.

### 2.3 Event Arrival Process

Background event interarrival times are independently sampled
from an exponential distribution with rate parameter $\lambda$.

$$
T \sim \operatorname{Exponential}(\lambda)
$$

The probability density function is

$$
f_T(t) = \lambda e^{-\lambda t}, \qquad t \geq 0
$$

The expected waiting time between consecutive events is

$$
\mathbb{E}[T] = \frac{1}{\lambda}
$$

The variance of the waiting time is

$$
\operatorname{Var}(T) = \frac{1}{\lambda^2}
$$

Under these assumptions, background event arrivals form a
homogeneous Poisson process.

The baseline arrival rate of 100 events per second corresponds
to an expected interarrival time of 10 milliseconds.

The market activity sensitivity experiment considers five
different arrival rates.

| Arrival rate | Expected interarrival time |
|---:|---:|
| 10 events/s | 100 ms |
| 25 events/s | 40 ms |
| 50 events/s | 20 ms |
| 100 events/s | 10 ms |
| 200 events/s | 5 ms |

The arrival rate remains constant within each simulation.
The model therefore excludes intraday seasonality and
clustering in background event arrivals.

### 2.4 Paired Simulation Design

Each experimental observation consists of two separate market
simulations initialized with identical background market
parameters and the same random seed.

One simulation executes the parent order immediately. The
other executes the parent order using a TWAP schedule.

The paired design uses common random numbers to reduce
variation attributable to differences in generated background
market conditions.

Each market undergoes a 60-second warm-up period prior to
parent order submission. During this period, background limit
orders, market orders, and cancellation events establish the
initial order book.

The best bid and best ask are recorded immediately before
strategy execution begins.

The two strategies operate on separate order book instances.
Their subsequent liquidity consumption and order book states
may diverge as execution progresses.

The simulation framework evaluates seeds 1 through 100 for
each experimental configuration.

Paired execution cost differences are calculated only when
both strategies fully execute the requested parent quantity
and the required benchmark prices are available.

Incomplete executions remain included in fill rate and order
completion statistics.

## 3. Execution Strategies

### 3.1 Immediate Market Execution

Immediate execution serves as the baseline strategy.

The entire parent order is submitted as a single market
order immediately following the market warm-up period.

For a parent order of quantity $Q$ submitted at time $t_0$,
the execution schedule contains one child order.

$$
q_0 = Q
$$

$$
t_0^{\mathrm{submit}} = t_0
$$

The order consumes available opposing liquidity according
to price-time priority.

When the requested quantity exceeds the available liquidity
at the best opposing price, execution continues across
additional price levels.

If insufficient liquidity exists across the order book,
the remaining quantity expires unfilled.

Immediate execution provides a benchmark for measuring
the cost of consuming available liquidity at a single
point in time.

The implementation uses the same scheduling and execution
infrastructure as TWAP, configured with a single execution
slice. This keeps the matching and accounting logic
consistent across both strategies.

### 3.2 Time-Weighted Average Price Execution

The TWAP strategy divides a parent order into smaller
market orders submitted at equally spaced time intervals.

Let:

- $Q$ denote the requested parent quantity.
- $N$ denote the number of execution slices.
- $T$ denote the execution duration in seconds.
- $t_0$ denote the beginning of the execution window.

The interval between consecutive submissions is

$$
\Delta t = \frac{T}{N}
$$

Child order $i$ is submitted at

$$
t_i = t_0 + i\Delta t,
\qquad i = 0,1,\ldots,N-1
$$

Since RiskBook represents quantities using whole shares,
the parent quantity is divided using integer division.

The base child quantity is

$$
q_{\text{base}} =
\left\lfloor \frac{Q}{N} \right\rfloor
$$

The remaining shares are calculated as

$$
r = Q \bmod N
$$

The first $r$ child orders receive one additional share.

$$
q_i =
\begin{cases}
q_{\text{base}} + 1, & i < r \\
q_{\text{base}}, & i \geq r
\end{cases}
$$

This guarantees conservation of the scheduled parent quantity.

$$
\sum_{i=0}^{N-1} q_i = Q
$$

The baseline execution configuration uses the following
parameters.

| Parameter | Value |
|---|---:|
| Parent quantity | 10,000 shares |
| Execution duration | 120 seconds |
| Execution slices | 12 |
| Submission interval | 10 seconds |
| Base child quantity | 833 shares |
| Remaining shares | 4 |

The first four child orders contain 834 shares each.
The remaining eight child orders contain 833 shares each.

The first child order is submitted at the beginning of the
execution window. The final child order is submitted
110 seconds later.

Between submissions, the simulator processes background
market events that may replenish or consume available
liquidity.

The schedule is predetermined and remains independent
of observed market volume, order book depth, and price
movements.

## 4. Execution Performance Metrics

### 4.1 Average Execution Price

A parent order may generate multiple trades across
different price levels and execution times.

Let $p_j$ represent the dollar price of trade $j$ and
$q_j$ represent its executed quantity.

For an order producing $M$ trades, total executed
quantity is

$$
Q_{\text{exec}} = \sum_{j=1}^{M} q_j
$$

Total executed notional value is

$$
V_{\text{exec}} = \sum_{j=1}^{M} p_j q_j
$$

The volume-weighted average execution price is

$$
\bar{P}_{\text{exec}} =
\frac{V_{\text{exec}}}{Q_{\text{exec}}}
$$

Equivalently,

$$
\bar{P}_{\text{exec}} =
\frac{\sum_{j=1}^{M} p_j q_j}
{\sum_{j=1}^{M} q_j}
$$

This calculation weights each execution price by the
number of shares traded at that price.

The average execution price is undefined when no shares
are executed.

### 4.2 Arrival Midpoint Benchmark

Execution performance is measured relative to the
order book midpoint immediately before the first
strategy order is submitted.

Let $B_0$ denote the best bid and $A_0$ denote the
best ask at arrival, both expressed in dollars.

The arrival midpoint is

$$
P_{\text{arrival}} =
\frac{B_0 + A_0}{2}
$$

RiskBook stores order book prices in integer cents.
The midpoint calculation therefore incorporates a
conversion from cents to dollars.

$$
P_{\text{arrival}} =
\frac{B_{\text{ticks}} + A_{\text{ticks}}}{200}
$$

The arrival midpoint provides a common reference price
for evaluating execution performance across strategies
within each paired simulation.

If either side of the order book is empty at arrival,
the midpoint is unavailable and metrics requiring that
benchmark remain undefined.

### 4.3 Execution Cost in Dollars

Execution cost measures the difference between the
average execution price and the arrival midpoint,
adjusted for trade direction and executed quantity.

Define the direction variable $s$ as

$$
s =
\begin{cases}
+1, & \text{buy order} \\
-1, & \text{sell order}
\end{cases}
$$

The direction-adjusted price difference is

$$
\Delta P =
s(\bar{P}_{\text{exec}} - P_{\text{arrival}})
$$

Execution cost in dollars is

$$
C_{\text{USD}} =
s(\bar{P}_{\text{exec}} - P_{\text{arrival}})
Q_{\text{exec}}
$$

Positive values indicate an unfavorable execution price
relative to the arrival midpoint. Negative values indicate
a favorable execution price.

The calculation measures the execution cost of filled
shares. It excludes explicit commissions, exchange fees,
and the opportunity cost of unexecuted shares.

Consequently, the reported metric captures the executed
component of implementation shortfall.

### 4.4 Execution Cost in Basis Points

Dollar execution costs depend on order quantity and
the underlying instrument's price.

To facilitate comparisons across different order sizes,
execution costs are also expressed in basis points (bps).

One basis point is equivalent to 0.01%.

$$
1\text{ bp} = 0.0001
$$

Direction-adjusted execution cost in basis points is

$$
C_{\text{bps}} =
s\left(
\frac{\bar{P}_{\text{exec}} - P_{\text{arrival}}}
{P_{\text{arrival}}}
\right) \times 10{,}000
$$

This normalization expresses execution costs relative
to the arrival benchmark price.

For example, purchasing shares at an average execution
price of 100.05 USD against an arrival midpoint of
100.00 USD produces an execution cost of

$$
\frac{100.05 - 100.00}{100.00}
\times 10{,}000 = 5\text{ bps}
$$

Basis-point measurements are particularly useful when
evaluating execution performance across different
parent order quantities.

### 4.5 Fill Rate and Full Order Completion

Execution costs alone provide an incomplete description
of strategy performance when available liquidity is limited.

The fill rate measures the fraction of requested shares
that successfully execute.

$$
F = \frac{Q_{\text{exec}}}{Q}
$$

For $n$ experimental observations, the mean fill rate is

$$
\bar{F} = \frac{1}{n}\sum_{k=1}^{n}F_k
$$

Full order completion is represented by an indicator
variable.

$$
I_k =
\begin{cases}
1, & Q_{\text{exec},k} = Q_k \\
0, & Q_{\text{exec},k} < Q_k
\end{cases}
$$

The empirical full order completion rate is

$$
R_{\text{complete}} =
\frac{1}{n}\sum_{k=1}^{n}I_k
$$

These metrics capture different aspects of execution
quality.

Mean fill rate measures the average fraction of shares
executed. Full order completion rate measures the
frequency with which the entire requested quantity
is successfully executed.

Both measurements are reported to distinguish partial
liquidity availability from complete execution.

### 4.6 Paired Execution Savings

For each comparable simulation pair $k$, execution
savings are defined as the difference between immediate
execution cost and TWAP execution cost.

$$
D_k =
C_{\text{Immediate},k} - C_{\text{TWAP},k}
$$

A positive value indicates lower execution costs under
TWAP. A negative value indicates lower execution costs
under immediate execution.

For $n$ comparable pairs, mean execution savings are

$$
\bar{D} = \frac{1}{n}\sum_{k=1}^{n}D_k
$$

Savings are calculated separately in dollars and basis
points.

The relative reduction in mean dollar execution cost is

$$
R_{\text{cost}} =
\frac{
\bar{C}_{\text{Immediate}} -
\bar{C}_{\text{TWAP}}
}{
\bar{C}_{\text{Immediate}}
}
\times 100\%
$$

The empirical TWAP win rate is calculated as

$$
R_{\text{win}} =
\frac{N_{\text{TWAP wins}}}{N_{\text{comparable}}}
$$

Only paired observations with complete execution under
both strategies and available benchmark prices contribute
to execution savings and win rate calculations.

When no comparable pairs exist, these measurements are
reported as unavailable.

This restriction prevents incomplete orders from
appearing artificially inexpensive because fewer shares
were executed. It also means that cost comparisons are
conditional on successful completion under both strategies.

## 5. Statistical Methodology

### 5.1 Descriptive Statistics

The baseline experiment consists of 100 paired observations,
each generated using a distinct random seed.

Statistical analysis is performed on immediate execution
costs, TWAP execution costs, and paired execution savings.

For a sample of paired differences
$D_1, D_2, \ldots, D_n$, the sample mean is

$$
\bar{D} = \frac{1}{n}\sum_{k=1}^{n}D_k
$$

The sample variance is

$$
s_D^2 =
\frac{1}{n-1}
\sum_{k=1}^{n}(D_k-\bar{D})^2
$$

The sample standard deviation is

$$
s_D =
\sqrt{
\frac{1}{n-1}
\sum_{k=1}^{n}(D_k-\bar{D})^2
}
$$

The analysis also reports the median, minimum, maximum,
first quartile, third quartile, and interquartile range.

The interquartile range is defined as

$$
\mathrm{IQR} = Q_3 - Q_1
$$

Quartiles are calculated using the inclusive quantile
method provided by Python's standard statistics library.

Together, these descriptive statistics characterize the
central tendency and dispersion of simulated execution
outcomes.

### 5.2 Standard Error

The standard error estimates the sampling variability
of the mean paired execution savings.

Assuming independent observations across simulation seeds,
the estimated standard error is

$$
\mathrm{SE}(\bar{D}) =
\frac{s_D}{\sqrt{n}}
$$

For the baseline experiment,

$$
\mathrm{SE}(\bar{D}) =
\frac{35.540629}{\sqrt{100}}
\approx 3.554063\text{ USD}
$$

The standard deviation measures dispersion across individual
simulation outcomes. The standard error quantifies uncertainty
in the estimated mean.

Under independent sampling with finite variance, the standard
error decreases proportionally to the inverse square root
of the number of observations.

$$
\mathrm{SE}(\bar{D}) \propto \frac{1}{\sqrt{n}}
$$

### 5.3 Student's t-Confidence Interval

A two-sided 95% Student's t-confidence interval is
constructed for mean paired execution savings.

The interval is calculated as

$$
\bar{D}
\pm
t_{1-\alpha/2,n-1}
\frac{s_D}{\sqrt{n}}
$$

where $\alpha = 0.05$ and $n = 100$.

The baseline experiment has 99 degrees of freedom.

$$
t_{0.975,99} \approx 1.984217
$$

The estimated margin of error is

$$
\mathrm{ME} =
1.984217 \times 3.554063
\approx 7.05203\text{ USD}
$$

The resulting confidence interval is

$$
159.0449 \pm 7.05203
$$

$$
\mathrm{CI}_{95\%} =
[151.99,\ 166.10]\text{ USD}
$$

The interval is constructed from within-seed execution
cost differences to preserve the paired experimental design.

The statistical interpretation assumes independence across
simulation seeds. The t-interval is exact under normally
distributed paired differences and provides an approximate
interval under suitable large-sample conditions.

The estimated interval quantifies sampling uncertainty
within the specified simulation model. It does not capture
uncertainty arising from the choice of market model or
its underlying assumptions.

### 5.4 Percentile Bootstrap

A nonparametric percentile bootstrap provides an additional
estimate of uncertainty in mean execution savings.

The bootstrap operates directly on the observed paired
execution cost differences.

Each bootstrap sample contains 100 observations drawn
with replacement from the original set of 100 paired
differences.

For bootstrap repetition $b$, the resampled mean is

$$
\bar{D}^{*(b)} =
\frac{1}{n}\sum_{k=1}^{n}D_k^{*(b)}
$$

The procedure is repeated 10,000 times.

| Parameter | Value |
|---|---:|
| Original observations | 100 |
| Observations per resample | 100 |
| Bootstrap repetitions | 10,000 |
| Bootstrap random seed | 42 |
| Confidence level | 95% |

The percentile confidence interval is calculated using
the 2.5th and 97.5th percentiles of the bootstrap
mean distribution.

$$
\mathrm{CI}_{95\%}^{*} =
\left[
Q_{0.025}(\bar{D}^{*}),
Q_{0.975}(\bar{D}^{*})
\right]
$$

The resulting bootstrap confidence interval is

$$
[151.98,\ 165.98]\text{ USD}
$$

Resampling paired differences preserves the within-seed
relationship between the two execution strategies.

The bootstrap interval closely agrees with the Student's
t-confidence interval. Both procedures produce similar
estimates of sampling uncertainty under the baseline
experimental configuration.

## 6. Baseline Experimental Results

### 6.1 Experimental Configuration

The baseline experiment compares immediate market execution
with TWAP under identical initial market configurations.

| Parameter | Value |
|---|---:|
| Instrument count | 1 |
| Parent order side | Buy |
| Requested quantity | 10,000 shares |
| Reference price | $100.00 |
| Background arrival rate | 100 events/second |
| Market warm-up | 60 seconds |
| Execution duration | 120 seconds |
| Immediate execution slices | 1 |
| TWAP execution slices | 12 |
| Random seeds | 1–100 |
| Paired experiments | 100 |
| Total strategy simulations | 200 |
| Comparable pairs | 100 |

Both strategies fully executed the requested parent
quantity in all 100 baseline experiments.

The complete experimental dataset and statistical
summary are available below.

- [Execution comparison dataset](../data/experiments/execution_comparison.csv)
- [Descriptive statistics](../data/experiments/execution_statistics.csv)

### 6.2 Execution Cost Comparison

![Baseline execution strategy analysis](figures/execution_research_overview.png)

*Figure 1. Execution cost distributions, paired execution
outcomes, confidence intervals, and cumulative mean savings
across 100 paired experiments.*

TWAP achieved lower execution costs in all 100 comparable
baseline observations.

| Statistic | Immediate | TWAP |
|---|---:|---:|
| Mean cost (USD) | 531.18 | 372.13 |
| Median cost (USD) | 528.25 | 384.22 |
| Standard deviation (USD) | 106.90 | 107.05 |
| Minimum cost (USD) | 294.46 | 146.45 |
| Maximum cost (USD) | 744.89 | 600.37 |
| First quartile (USD) | 453.56 | 298.47 |
| Third quartile (USD) | 612.80 | 451.03 |
| Mean cost (bps) | 5.312 | 3.721 |

Immediate execution produced a mean cost of 531.18 USD.
TWAP produced a mean cost of 372.13 USD.

The relative reduction in mean execution cost was

$$
\frac{531.1778 - 372.1329}{531.1778}
\times 100\%
\approx 29.94\%
$$

Both strategies exhibited similar standard deviations
in their individual execution costs.

The principal observed difference was a reduction in
average execution cost under the TWAP schedule.

### 6.3 Distribution of Paired Execution Savings

![Distribution of paired execution savings](figures/execution_savings_distribution.png)

*Figure 2. Distribution of immediate execution costs minus
TWAP execution costs across the baseline simulation pairs.*

| Statistic | Paired savings |
|---|---:|
| Mean (USD) | 159.04 |
| Median (USD) | 157.47 |
| Standard deviation (USD) | 35.54 |
| Standard error (USD) | 3.55 |
| Minimum (USD) | 58.45 |
| Maximum (USD) | 275.56 |
| First quartile (USD) | 134.12 |
| Third quartile (USD) | 179.81 |
| Interquartile range (USD) | 45.69 |
| Mean savings (bps) | 1.590 |
| TWAP wins | 100 |
| Immediate wins | 0 |
| Ties | 0 |

All observed paired differences were positive.

The smallest observed execution cost reduction was
58.45 USD, while the largest was 275.56 USD.

The observed baseline win rate was 100%. This result
applies to the evaluated seeds and market configuration
and does not establish that TWAP will outperform immediate
execution under arbitrary market conditions.

### 6.4 Paired Cost Relationship

![Paired execution costs](figures/paired_execution_costs.png)

*Figure 3. Immediate and TWAP execution costs for each
paired simulation. The diagonal represents equal costs.*

The observed Pearson correlation coefficient between
immediate and TWAP execution costs was approximately 0.945.

Market conditions associated with higher immediate
execution costs generally produced higher TWAP costs
as well.

The variance of paired differences satisfies

$$
\operatorname{Var}(X-Y) =
\operatorname{Var}(X) +
\operatorname{Var}(Y) -
2\operatorname{Cov}(X,Y)
$$

where $X$ represents immediate execution cost and $Y$
represents TWAP execution cost.

The strong positive association between strategy costs
helps explain the smaller standard deviation of paired
savings relative to the standard deviations of the
individual strategies.

The observed standard deviations were approximately
106.90 USD for immediate execution, 107.05 USD for TWAP,
and 35.54 USD for paired savings.

### 6.5 Confidence Intervals

![Confidence intervals for mean savings](figures/execution_confidence_intervals.png)

*Figure 4. Comparison of Student's t and percentile
bootstrap confidence intervals for mean paired savings.*

| Method | Lower bound (USD) | Upper bound (USD) |
|---|---:|---:|
| Student's t | 151.99 | 166.10 |
| Percentile bootstrap | 151.98 | 165.98 |

Both confidence intervals lie entirely above zero.

The results provide evidence of positive mean execution
savings under the specified baseline market model.

The similarity between the intervals indicates that the
estimated uncertainty is consistent across the two
statistical procedures for this sample.

### 6.6 Cumulative Mean Savings

![Cumulative mean execution savings](figures/execution_mean_convergence.png)

*Figure 5. Cumulative mean paired execution savings as
the number of simulation observations increases.*

The cumulative mean after $m$ observations is

$$
\bar{D}_m =
\frac{1}{m}\sum_{k=1}^{m}D_k
$$

The cumulative mean exhibits greater fluctuations during
the initial observations and becomes more stable as
additional simulation pairs are incorporated.

The final sample mean is 159.0449 USD.

The observed stabilization provides a descriptive
assessment of the estimate's sensitivity to sample size.
The trajectory depends on the ordering of observations
and does not independently establish convergence or
eliminate sampling uncertainty.

## 7. Order Size Sensitivity Analysis

### 7.1 Experimental Design

The baseline experiment evaluates a fixed parent quantity
of 10,000 shares.

A sensitivity analysis extends this experiment across
nine parent order quantities ranging from 100 to 50,000
shares.

The objective is to investigate how requested order size
influences execution costs, liquidity consumption, and
the probability of completing an order.

The following parameters remain fixed across configurations.

| Parameter | Value |
|---|---:|
| Background arrival rate | 100 events/second |
| Market warm-up | 60 seconds |
| Execution duration | 120 seconds |
| TWAP slices | 12 |
| Seeds per configuration | 100 |
| Parent order configurations | 9 |
| Paired experiments | 900 |
| Total strategy simulations | 1,800 |

The evaluated parent quantities are

$$
Q \in \{100, 250, 500, 1000, 2500, 5000, 10000, 25000, 50000\}
$$

Each configuration uses the same set of 100 simulation
seeds to facilitate comparisons across order sizes.

The 10,000-share configuration reproduces the original
baseline experiment and provides a consistency check
between the two experimental implementations.

The underlying datasets are available below.

- [Individual order size observations](../data/experiments/order_size_observations.csv)
- [Order size summary statistics](../data/experiments/order_size_summary.csv)

### 7.2 Experimental Results

![Order size sensitivity analysis](figures/order_size_sensitivity_overview.png)

*Figure 6. TWAP win rates, mean execution savings,
average fill rates, and full order completion rates
across nine parent order quantities.*

Of the 900 paired experiments, 791 produced comparable
execution cost observations.

The remaining 109 pairs contained incomplete executions
and were excluded from paired cost comparisons.

| Shares | Comparable pairs | TWAP wins | Win rate | Mean savings (bps) |
|---:|---:|---:|---:|---:|
| 100 | 100 | 69 | 69% | 0.58 |
| 250 | 100 | 82 | 82% | 1.06 |
| 500 | 100 | 95 | 95% | 1.39 |
| 1,000 | 100 | 98 | 98% | 1.58 |
| 2,500 | 100 | 100 | 100% | 1.57 |
| 5,000 | 100 | 100 | 100% | 1.48 |
| 10,000 | 100 | 100 | 100% | 1.59 |
| 25,000 | 91 | 91 | 100% | 2.45 |
| 50,000 | 0 | N/A | N/A | N/A |

The observed frequency of lower TWAP execution costs
increased from 69% at 100 shares to 100% at 2,500
shares.

TWAP achieved lower execution costs in every comparable
observation at the evaluated quantities from 2,500
through 25,000 shares.

At 50,000 shares, no paired observation satisfied the
full execution requirement for both strategies.

### 7.3 Execution Savings and Order Size

![Mean execution savings by order size](figures/order_size_savings_bps.png)

*Figure 7. Mean paired TWAP execution savings in basis
points across parent order quantities. The horizontal
axis uses a logarithmic scale.*

Mean savings increased from approximately 0.58 basis
points at 100 shares to 1.58 basis points at 1,000
shares.

For smaller parent orders, immediate execution may
consume only a limited portion of the liquidity available
at the best opposing price levels.

As order quantity increases, immediate execution can
consume additional price levels and encounter less
favorable execution prices.

TWAP distributes liquidity consumption across multiple
submission times, allowing background limit orders to
replenish the order book between executions.

The relationship between order quantity and proportional
execution savings was not strictly monotonic.

Mean savings declined from 1.58 basis points at 1,000
shares to 1.48 basis points at 5,000 shares before
increasing to 1.59 basis points at 10,000 shares.

The largest observed mean savings among comparable
configurations occurred at 25,000 shares, reaching
approximately 2.45 basis points.

This estimate is conditional on the 91 observations
in which both strategies completed the parent order.

### 7.4 Liquidity Constraints and Order Completion

![Average fill rate by order size](figures/order_size_fill_rates.png)

*Figure 8. Mean fraction of requested shares executed
under each strategy.*

| Shares | Immediate fill rate | TWAP fill rate |
|---:|---:|---:|
| 100 | 100% | 100% |
| 250 | 100% | 100% |
| 500 | 100% | 100% |
| 1,000 | 100% | 100% |
| 2,500 | 100% | 100% |
| 5,000 | 100% | 100% |
| 10,000 | 100% | 100% |
| 25,000 | 99.63% | 100% |
| 50,000 | 56.14% | 100% |

Both execution strategies achieved complete execution
across all observations through 10,000 shares.

At 25,000 shares, immediate execution achieved a mean
fill rate of approximately 99.63%, while completing
91% of parent orders.

At 50,000 shares, immediate execution achieved a mean
fill rate of approximately 56.14%, with no fully
completed parent orders.

TWAP achieved complete execution across all evaluated
order sizes under the specified simulation configuration.

![Full order completion by order size](figures/order_size_completion_rates.png)

*Figure 9. Percentage of parent orders fully executed
under each strategy.*

These findings illustrate the distinction between
partial liquidity availability and full execution
capacity.

The discrepancy between average fill rate and order
completion rate becomes particularly relevant when
evaluating large parent orders.

### 7.5 Conditional Cost Comparisons

Execution cost comparisons are restricted to observations
in which both strategies fully execute the parent order.

Let $F_I$ and $F_T$ denote the fill rates of immediate
execution and TWAP, respectively.

For a fixed parent quantity, the reported mean savings
estimate the conditional expectation

$$
\mathbb{E}
\left[
D \mid F_I = 1,\ F_T = 1
\right]
$$

Conditioning on successful execution can introduce
selection effects because market conditions associated
with incomplete orders are excluded from the cost
comparison.

At 25,000 shares, nine observations were excluded because
immediate execution failed to complete the parent order.

At 50,000 shares, all 100 observations were excluded
from paired execution cost calculations.

Consequently, execution savings at larger quantities
must be interpreted alongside fill rates and completion
statistics.

An extension incorporating the opportunity cost of
unexecuted shares would allow a broader comparison of
execution outcomes across incomplete orders.

## 8. Market Activity and Execution Duration Sensitivity

### 8.1 Experimental Design

A second sensitivity study investigates how background
market activity and execution duration jointly influence
execution performance.

The experiment uses a full factorial design consisting
of five background event arrival rates and five execution
durations.

The evaluated arrival rates are

$$
\lambda \in \{10,\ 25,\ 50,\ 100,\ 200\}
$$

measured in background events per second.

The evaluated execution durations are

$$
T \in \{15,\ 30,\ 60,\ 120,\ 240\}
$$

measured in seconds.

Every combination of arrival rate and execution duration
is evaluated using 100 simulation seeds.

| Parameter | Value |
|---|---:|
| Parent quantity | 10,000 shares |
| Market warm-up | 60 seconds |
| TWAP slices | 12 |
| Arrival rates | 5 |
| Execution durations | 5 |
| Experimental configurations | 25 |
| Seeds per configuration | 100 |
| Paired experiments | 2,500 |
| Total strategy simulations | 5,000 |

The number of TWAP slices remains fixed across execution
durations. Changing the duration therefore changes the
time interval between consecutive child orders.

The underlying datasets are available below.

- [Market activity observations](../data/experiments/market_activity_observations.csv)
- [Market activity summary statistics](../data/experiments/market_activity_summary.csv)

### 8.2 Expected Background Activity Between Submissions

With a fixed number of TWAP slices, the interval between
consecutive submissions is

$$
\Delta t = \frac{T}{N}
$$

Under the homogeneous Poisson arrival model, the expected
number of background events occurring during this interval is

$$
\mathbb{E}[N_{\Delta t}] =
\lambda\Delta t
$$

Substituting the TWAP scheduling interval gives

$$
\mathbb{E}[N_{\Delta t}] =
\frac{\lambda T}{N}
$$

For the fixed 12-slice schedule, the resulting submission
intervals are

| Duration (seconds) | Submission interval (seconds) |
|---:|---:|
| 15 | 1.25 |
| 30 | 2.50 |
| 60 | 5.00 |
| 120 | 10.00 |
| 240 | 20.00 |

At an arrival rate of 10 events per second, extending
the execution duration from 15 to 240 seconds increases
the expected number of background events between
submissions from 12.5 to 200.

Additional background activity creates opportunities
for opposing limit orders to replenish available
liquidity between child order submissions.

The number of background events does not directly
measure net liquidity provision because the event stream
also contains market orders and cancellation requests.

### 8.3 Experimental Results

![Market activity and execution duration analysis](figures/market_activity_overview.png)

*Figure 10. Immediate execution fill rates, TWAP fill
rates, TWAP completion rates, and conditional execution
savings across 25 market configurations.*

Of the 2,500 paired experiments, 1,500 produced comparable
execution cost observations.

The remaining 1,000 pairs were excluded from cost
comparisons because immediate execution did not fully
complete the parent order.

At arrival rates of 50, 100, and 200 events per second,
both strategies achieved complete execution across all
evaluated durations and simulation seeds.

At arrival rates of 10 and 25 events per second,
immediate execution encountered insufficient opposing
liquidity across every evaluated seed.

Increasing the execution duration improved TWAP fill
rates and order completion under these lower-activity
market configurations.

### 8.4 Immediate Execution and Initial Liquidity

![Immediate execution mean fill rate](figures/market_activity_immediate_fill.png)

*Figure 11. Mean immediate execution fill rates across
background arrival rates and execution durations.*

| Arrival rate (events/s) | Mean fill rate | Completion rate |
|---:|---:|---:|
| 10 | 29.63% | 0% |
| 25 | 71.28% | 0% |
| 50 | 100% | 100% |
| 100 | 100% | 100% |
| 200 | 100% | 100% |

Immediate execution results remained unchanged across
execution durations for each fixed arrival rate.

The entire parent order is submitted at the beginning
of the execution window, making its execution outcome
dependent on the liquidity available at arrival.

Changing the subsequent execution duration does not
alter the initial order book state.

The independent validation script verifies this
consistency across execution durations.

The observed relationship between background activity
and initial liquidity also reflects the fixed 60-second
market warm-up period.

Higher arrival rates generate more expected background
events during warm-up and can produce greater initial
order book depth under this model.

### 8.5 TWAP Fill Rates and Order Completion

![TWAP mean fill rate](figures/market_activity_twap_fill.png)

*Figure 12. Mean TWAP fill rates across market activity
and execution duration configurations.*

The strongest sensitivity to execution duration occurred
at the lowest background arrival rate.

At 10 background events per second, the observed results
were

| Duration (s) | Mean fill rate | Completion rate |
|---:|---:|---:|
| 15 | 43.09% | 0% |
| 30 | 53.62% | 0% |
| 60 | 72.50% | 0% |
| 120 | 96.93% | 51% |
| 240 | 100% | 100% |

Extending execution duration from 15 to 240 seconds
increased the average executed fraction by approximately
56.91 percentage points.

At 120 seconds, TWAP executed approximately 96.93% of
requested shares on average, while only 51% of parent
orders completed entirely.

![TWAP full order completion](figures/market_activity_twap_completion.png)

*Figure 13. Empirical probability of fully completing
the TWAP parent order.*

At 25 background events per second, the corresponding
results were

| Duration (s) | Mean fill rate | Completion rate |
|---:|---:|---:|
| 15 | 91.39% | 32% |
| 30 | 98.80% | 82% |
| 60 | 100% | 100% |
| 120 | 100% | 100% |
| 240 | 100% | 100% |

These observations demonstrate that high average fill
rates can coexist with substantial probabilities of
incomplete execution.

Execution duration had a particularly strong association
with completion rates in the lower-activity configurations.

### 8.6 Execution Cost Sensitivity

![Mean TWAP savings for comparable pairs](figures/market_activity_savings.png)

*Figure 14. Mean paired execution savings in basis points.
Unavailable cells indicate configurations with no fully
comparable execution pairs.*

Mean execution savings for comparable configurations
are summarized below.

| Events/s | 15 s | 30 s | 60 s | 120 s | 240 s |
|---:|---:|---:|---:|---:|---:|
| 10 | N/A | N/A | N/A | N/A | N/A |
| 25 | N/A | N/A | N/A | N/A | N/A |
| 50 | 1.17 | 1.68 | 2.14 | 2.50 | 2.71 |
| 100 | 0.85 | 1.14 | 1.38 | 1.59 | 1.68 |
| 200 | 0.75 | 0.95 | 1.11 | 1.17 | 1.24 |

All reported values are expressed in basis points.

Within each arrival rate supporting comparable observations,
mean TWAP execution savings increased across the evaluated
execution durations.

The largest observed mean savings occurred at 50 background
events per second and an execution duration of 240 seconds,
reaching approximately 2.71 basis points.

For each fixed execution duration, the observed mean
savings decreased as the arrival rate increased from
50 to 200 events per second.

One possible explanation is that greater initial order
book depth reduces the cost of immediate execution,
leaving less opportunity for improvement through
order splitting.

Further experiments controlling for initial order book
depth would be required to isolate this mechanism.

The 100-event-per-second, 120-second configuration
reproduced the baseline mean savings of approximately
1.59 basis points.

### 8.7 Interpretation

The market activity sensitivity study identifies two
distinct execution challenges.

Under low background activity, limited available liquidity
restricts the fraction of the parent order that can be
executed immediately.

Extending the TWAP execution window provides additional
opportunities for liquidity replenishment and improves
the observed completion rates.

Under higher background activity, both strategies
consistently complete the requested quantity. Execution
cost then becomes the primary differentiating metric
within the evaluated configurations.

The observed results indicate that execution performance
depends jointly on initial liquidity, background activity,
and the timing of child order submissions.

Longer execution windows also increase exposure to potential
price movements in real markets. The fixed reference price
used in these experiments limits the simulator's ability
to represent this source of execution risk.

The observed benefits of longer execution durations should
therefore be interpreted within the assumptions of the
synthetic market model.

## 9. Limitations

### 9.1 Synthetic Market Environment

The experiments use a synthetic order-flow model with
predefined probability distributions and configurable
market parameters.

The simulator has not been calibrated against historical
exchange order book data.

Consequently, the observed execution costs, liquidity
conditions, and strategy performance reflect the behavior
of the implemented model.

The results should be interpreted as computational
experiments investigating execution mechanics under
controlled conditions.

Further empirical validation would be necessary before
drawing conclusions about execution performance in
real financial markets.

### 9.2 Fixed Reference Price

The market generator uses a fixed reference price of
100.00 USD throughout each simulation.

Generated limit order prices remain within ten ticks
of this reference price.

This configuration limits the magnitude of directional
price movements and constrains the range of available
execution prices.

A strategy distributing purchases over time may encounter
increasingly unfavorable prices in a rising market.
Similarly, a sell strategy may encounter unfavorable
prices during a declining market.

The current model restricts the representation of these
risks.

The favorable TWAP results may therefore depend partly
on the combination of a fixed reference price and
repeated liquidity replenishment near that price.

### 9.3 Order-Flow Assumptions

Background event arrivals follow a homogeneous Poisson
process with a constant arrival rate within each simulation.

Event types, order sides, quantities, and limit price
offsets are generated using predefined probability
distributions.

These assumptions simplify reproducibility and permit
controlled parameter comparisons.

However, financial markets can exhibit time-varying
activity, persistent order-flow imbalance, clustered
arrivals, and changes in liquidity associated with
market conditions.

The background order generator does not explicitly model
strategic participants adapting their behavior in response
to the execution strategy.

Although strategy orders mechanically alter the order
book, subsequent background order generation remains
governed by the configured stochastic process.

This limits the representation of permanent market
impact, information leakage, and adaptive liquidity
provision.

### 9.4 Initial Liquidity and Warm-Up Period

Every experiment uses a fixed 60-second market warm-up.

Changing the background arrival rate therefore changes
the expected number of events processed before strategy
execution begins.

For warm-up duration $W$, the expected background event
count is

$$
\mathbb{E}[N_W] = \lambda W
$$

At 10 events per second, the expected warm-up event
count is 600. At 200 events per second, the expected
count increases to 12,000.

The market activity experiment consequently varies both
the initial liquidity formation process and the rate of
background activity during execution.

A controlled experiment using identical initial order
book snapshots would help isolate the effect of liquidity
replenishment during execution.

### 9.5 Incomplete Execution and Opportunity Cost

The execution cost metric measures the direction-adjusted
difference between realized execution prices and the
arrival midpoint for executed shares.

The current analysis excludes commissions, exchange
fees, rebates, and the opportunity cost associated
with unexecuted quantities.

Paired execution cost comparisons require both strategies
to complete the requested parent order.

This restriction avoids directly comparing execution
costs associated with different executed quantities.

However, it also introduces a conditional sampling
requirement that can exclude observations associated
with limited liquidity.

A complete implementation shortfall framework would
incorporate the economic consequences of incomplete
execution alongside realized transaction costs.

### 9.6 Statistical and Experimental Scope

Each experimental configuration is evaluated using
100 simulation seeds.

The resulting confidence intervals quantify sampling
uncertainty under the specified market model.

They do not account for uncertainty in model selection,
parameter calibration, or the applicability of the
synthetic market assumptions.

The same seeds are reused across experimental configurations
to support controlled comparisons.

Some configurations also intentionally reproduce the
baseline experiment.

The resulting 7,000 strategy simulations therefore include
repeated configurations and dependent observations across
the sensitivity studies.

The experiments should not be interpreted as 7,000
independent statistical observations.

Sensitivity results are primarily descriptive. Formal
simultaneous inference across all parameter combinations
is outside the scope of this study.

### 9.7 Execution Strategy Scope

The current experiments evaluate buy-side parent orders
using immediate execution and a deterministic TWAP schedule.

Both strategies submit market orders and operate under
the same matching rules.

The experiments exclude passive execution strategies,
adaptive order placement, network latency, queue position
optimization, and strategic responses from competing
market participants.

These extensions may introduce additional trade-offs
between execution cost, completion probability, and
exposure to price movements.

## 10. Reproducibility

### 10.1 Software Requirements

RiskBook uses C++20 for market simulation and execution
logic, with Python scripts supporting independent dataset
validation, statistical analysis, and visualization.

The research workflow requires the following software.

| Component | Purpose |
|---|---|
| C++20 compiler | Simulation and matching engine |
| CMake 3.20 or newer | Build configuration |
| Ninja | Build execution |
| GoogleTest | Automated unit testing |
| Python 3 | Validation and statistical analysis |
| Matplotlib | Research visualizations |
| NumPy | Numerical analysis and visualization |

The original development environment used Ubuntu,
GCC 15.2.0, and Python 3.14.4.

### 10.2 Repository Setup

Clone the repository and enter the project directory.

```bash
git clone https://github.com/myaqub28/riskbook-cpp-market-simulator.git
cd riskbook-cpp-market-simulator
```

Install the required development dependencies on Ubuntu.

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

### 10.3 Compilation and Unit Testing

Configure a Release build with automated testing enabled.

```bash
cmake -S . -B build-release -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DBUILD_TESTING=ON
```

Compile the project.

```bash
cmake --build build-release --parallel 4
```

Run the automated unit tests.

```bash
ctest --test-dir build-release \
    --output-on-failure \
    --no-tests=error
```

The test suite at the time of this study contained
283 tests covering the order book, market simulator,
execution strategies, and financial calculations.

### 10.4 Experimental Dataset Generation

Run the following commands from the repository root.

These commands regenerate the experimental CSV files
and may overwrite existing research outputs.

Generate the baseline execution comparison.

```bash
./build-release/riskbook_experiments
```

Generate the order size sensitivity study.

```bash
./build-release/riskbook_order_size_sensitivity
```

Generate the market activity sensitivity study.

```bash
./build-release/riskbook_market_activity
```

The experiment executables produce the following datasets.

| Dataset | Contents |
|---|---|
| `execution_comparison.csv` | 100 baseline pairs |
| `order_size_observations.csv` | 900 order size pairs |
| `order_size_summary.csv` | Nine order size summaries |
| `market_activity_observations.csv` | 2,500 market activity pairs |

All experimental datasets are stored in
[`data/experiments`](../data/experiments/).

### 10.5 Independent Dataset Validation

The validation scripts use Python's standard library
and independently check the generated financial results.

```bash
python3 scripts/validate_execution_results.py

python3 scripts/validate_order_size_sensitivity.py

python3 scripts/validate_market_activity.py
```

The validation procedures check dataset structure,
experimental configuration, financial calculations,
execution quantities, comparative statistics, and
consistency between overlapping baseline configurations.

The market activity validator also generates
`market_activity_summary.csv`.

The expected comparable observation counts are

| Experiment | Total pairs | Comparable pairs |
|---|---:|---:|
| Baseline | 100 | 100 |
| Order size | 900 | 791 |
| Market activity | 2,500 | 1,500 |

These counts describe the original reference experiments.

### 10.6 Statistical Analysis

Calculate the baseline descriptive statistics, confidence
intervals, and bootstrap estimates.

```bash
python3 scripts/analyze_execution_results.py
```

The analysis generates
[`execution_statistics.csv`](../data/experiments/execution_statistics.csv).

The bootstrap implementation uses 10,000 resamples
and a fixed random seed of 42.

### 10.7 Visualization Generation

Create and activate a Python virtual environment.

```bash
python3 -m venv .venv
source .venv/bin/activate
```

Install the visualization dependencies.

```bash
python -m pip install -r benchmarks/requirements.txt
```

Generate the execution strategy visualizations.

```bash
python scripts/plot_execution_results.py
```

Generate the order size sensitivity visualizations.

```bash
python scripts/plot_order_size_sensitivity.py
```

Generate the market activity visualizations.

```bash
python scripts/plot_market_activity.py
```

The generated figures are stored in
[`docs/figures`](figures/) using PNG and SVG formats.

### 10.8 Reproducibility Considerations

Fixed simulation seeds support deterministic reproduction
within the tested software environment.

The baseline and sensitivity datasets were regenerated
using a separate Release build and compared against the
original experimental outputs.

The regenerated datasets matched the original files
byte for byte in the development environment.

Differences in compiler versions, standard-library random
distribution implementations, floating-point behavior,
and dependency versions may affect exact numerical
reproduction across platforms.

The continuous integration workflow includes automated
compilation, unit testing, experimental dataset generation,
and independent financial validation.

The workflow configuration is available in
[GitHub Actions](../.github/workflows/ci.yml).

## 11. Future Research

### 11.1 Adaptive Execution Strategies

A natural extension is the implementation of
participation-of-volume (POV) execution.

A POV strategy adjusts its execution schedule according
to observed market trading volume.

Comparing immediate execution, TWAP, and POV would
allow further investigation of the trade-offs between
deterministic scheduling and liquidity-sensitive
execution.

Additional extensions include passive limit order
placement and adaptive execution based on observed
order book depth.

### 11.2 Stochastic Reference Price Dynamics

Introducing a time-varying reference price would
allow execution strategies to encounter directional
price movements and changing volatility.

Potential experiments include:

- Positive and negative price drift
- Multiple volatility regimes
- Temporary liquidity shocks
- Persistent order-flow imbalance
- Time-varying background arrival rates

These extensions would permit investigation of the
trade-off between liquidity replenishment and exposure
to adverse price movements during execution.

### 11.3 Implementation Shortfall

A more comprehensive transaction cost framework could
incorporate the opportunity cost associated with
unexecuted shares.

Such a framework would support comparisons between
strategies with different completion rates and provide
a broader assessment of execution quality under
liquidity constraints.

### 11.4 Portfolio Risk Analysis

Future development could integrate the execution engine
with a portfolio accounting framework tracking cash,
inventory, and mark-to-market profit and loss.

Potential risk measurements include Value at Risk (VaR)
and Expected Shortfall (ES).

Combining execution simulation with portfolio risk
analysis would allow investigation of how execution
decisions influence subsequent inventory exposure and
loss distributions.

### 11.5 Empirical Calibration

Historical order book and transaction data could be
used to estimate order arrival rates, trade size
distributions, cancellation behavior, and liquidity
profiles.

Empirical calibration would provide a basis for
evaluating the similarity between simulated and
observed market behavior.

Out-of-sample experiments could then investigate
whether the relationships observed in the synthetic
environment persist across different instruments
and market conditions.

## 12. Conclusion

This study investigated the relationship between execution
scheduling, order size, market activity, and transaction
costs using a C++20 limit order book simulator.

Three experimental studies evaluated immediate market
execution and TWAP across 3,500 paired experiments,
representing 7,000 strategy simulations.

Under the baseline configuration, TWAP reduced mean
execution costs from 531.18 USD to 372.13 USD.

The observed mean paired savings were 159.04 USD,
equivalent to approximately 1.59 basis points and a
29.94% reduction in mean execution cost.

The Student's t and percentile bootstrap confidence
intervals produced similar estimates of sampling
uncertainty.

Order size sensitivity experiments demonstrated that
the relative performance of TWAP depended on the
requested parent quantity.

For 100-share orders, TWAP achieved lower execution
costs in 69% of paired observations. For 10,000-share
orders, TWAP achieved lower execution costs in all
100 baseline observations.

At 50,000 shares, immediate execution filled approximately
56.14% of requested shares on average, while the TWAP
schedule completed every evaluated parent order.

The market activity experiments demonstrated a strong
relationship between execution duration and order
completion under limited liquidity.

At 10 background events per second, increasing the
execution duration from 15 to 240 seconds improved
the mean TWAP fill rate from approximately 43.09%
to 100%.

Across the evaluated configurations, the findings
highlight the importance of considering execution
cost, available liquidity, and order completion
together when evaluating execution strategies.

The results remain conditional on the synthetic
market environment, particularly its fixed reference
price and predefined order-flow distributions.

RiskBook provides a reproducible computational framework
for investigating these relationships and extending
the analysis toward adaptive execution, transaction
cost modeling, and portfolio risk.
