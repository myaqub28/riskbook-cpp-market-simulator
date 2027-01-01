# Pre-trade risk controls and execution outcomes

How much of an order can an execution strategy complete before a risk
limit prevents further trading? This study compares Immediate, TWAP and
POV under five sets of pre-trade constraints in RiskBook's simulated
limit order book.

The experiment covers 48 configurations, 100 matched simulation seeds
and three execution strategies, producing 14,400 observations.

A central result is that identical rejection rates can conceal substantial
differences in execution. With $750,000 of available cash, all three
strategies encountered a child rejection in every simulation. Immediate
executed no shares, while TWAP and POV executed approximately two-thirds
of the requested quantity.

The underlying control design is described in
[Pre-trade risk controls](pre-trade-risk.md).

## Research questions

1. How do child order size and notional limits affect execution?
2. Can scheduled execution preserve partial fills when cash is limited?
3. How do parent-level and child-level exposure checks interact?
4. What happens when multiple controls are enabled simultaneously?
5. How do execution costs and implementation shortfall compare when all
   three strategies can complete the order?

## Experimental design

Each simulation submits a buy order for 10,000 shares. Strategies operate
on separate accounts and use matched simulation seeds.

| Parameter | Value |
|---|---:|
| Parent quantity | 10,000 shares |
| Reference price | $100.00 |
| Background arrival rate | 100 events per second |
| Market warmup | 60 seconds |
| Execution horizon | 120 seconds |
| TWAP slices | 12 |
| POV target participation | 10% |
| POV observations | 12 |
| Simulation seeds | 1–100 |
| Strategies | Immediate, TWAP, POV |
| Experimental configurations | 48 |
| Observations | 14,400 |

Immediate submits the requested quantity through a single execution
slice. TWAP distributes the parent quantity across scheduled slices.
POV sizes submissions according to observed market activity.

Each configuration uses the same seed range. This permits comparison
of strategy outcomes under matched initial market conditions. Subsequent
book states can diverge as the strategies execute different orders.

### Study coverage

| Study | Configurations | Observations |
|---|---:|---:|
| Child quantity | 10 | 3,000 |
| Child notional | 10 | 3,000 |
| Available cash | 10 | 3,000 |
| Position and gross exposure | 10 | 3,000 |
| Combined controls | 8 | 2,400 |
| **Total** | **48** | **14,400** |

The first four studies include an unrestricted reference configuration.
Repeated reference configurations support consistency checks across
studies. They do not provide additional independent simulation seeds.

## Risk enforcement

The parent order is evaluated before scheduling. Each proposed child
order is then evaluated against the current book and the account state
resulting from earlier executions.

A rejected parent produces no executions. A child rejection stops the
remaining schedule while preserving earlier fills.

The simulator reconciles the final execution report against the
portfolio state. Rejected submissions cannot consume liquidity or
create additional owned fills.

An absent limit disables the corresponding check. A configured limit
of zero remains active. Equality with an applicable maximum is allowed.

### Observed outcomes

| Outcome | Observations | Share |
|---|---:|---:|
| Completed | 5,934 | 41.21% |
| Child rejected | 6,657 | 46.23% |
| Parent rejected | 1,809 | 12.56% |
| **Total** | **14,400** | **100.00%** |

These proportions describe the selected experimental grid. Several
configurations deliberately test restrictive boundaries, so the
aggregate rejection frequency should not be interpreted as an estimate
of rejection frequency in a live trading system.

## Measurement conventions

Let Q denote the requested quantity, q the executed quantity, A the
arrival midpoint, T the terminal midpoint and V the executed notional
in dollars.

### Execution outcomes

| Metric | Definition |
|---|---|
| Fill rate | 100 × q / Q |
| Completion | Indicator that q equals Q |
| Zero fill | Indicator that q equals zero |
| Partial fill | Indicator that 0 < q < Q |
| Parent rejection | Parent rejected before scheduling |
| Child rejection | Execution stopped by a child-level risk decision |
| Executed notional | Sum of execution price multiplied by quantity |

Completion and rejection rates are calculated across all 100 seeds
for each strategy and configuration. A partially filled order can
also have a child rejection.

### Financial measurements

For these buy orders, execution cost measures the difference between
the amount paid and the arrival value of the executed shares.

```text
Execution cost (USD) = V - q × A

Opportunity cost (USD) = (Q - q) × (T - A)

Implementation shortfall (USD)
    = Execution cost + Opportunity cost

Terminal P&L (USD) = q × T - V
```

Execution cost in basis points uses the arrival value of executed
shares. Opportunity cost and implementation shortfall use the arrival
value of the full parent order.

```text
Execution cost (bps) = 10,000 × Execution cost / (q × A)

Opportunity cost (bps) = 10,000 × Opportunity cost / (Q × A)

Implementation shortfall (bps)
    = 10,000 × Implementation shortfall / (Q × A)
```

For partially filled orders, the execution cost in basis points must
be weighted by the fill fraction before combining it with opportunity
cost in basis points.

```text
Shortfall (bps)
    = (q / Q) × Execution cost (bps) + Opportunity cost (bps)
```

The weighted expression applies when q is positive. When an admitted
order executes no shares, the dollar execution component is zero and
shortfall consists entirely of opportunity cost.

Execution cost per executed share is unavailable for zero-fill orders.
Parent rejections have no execution horizon or terminal valuation.
Unavailable measurements are excluded from the relevant financial
summaries. Genuine zero-valued measurements are retained.

Terminal P&L reflects the marked value of acquired inventory less the
amount paid. It excludes the opportunity cost of unexecuted shares.

## Statistical methodology

The analysis calculates 11 metrics for each of the three strategies
and each of the three pairwise strategy comparisons.

| Summary category | Rows |
|---|---:|
| Individual strategy summaries | 1,584 |
| Matched strategy comparisons | 1,584 |
| **Total** | **3,168** |

For a strategy pair, the difference for seed i is calculated in the
reported order.

```text
difference[i] = first_strategy[i] - second_strategy[i]
```

Only seeds with both measurements available contribute to a paired
financial comparison. Rate differences are reported in percentage
points.

For samples containing at least two matched observations, the analysis
reports a two-sided 95% Student t interval for the mean difference and
a 95% percentile bootstrap interval.

The bootstrap resamples matched differences with replacement using
5,000 draws and a fixed PCG64 seed of 53616. Constant differences
produce zero-width intervals. Samples with fewer than two observations
have no estimated interval.

Individual strategy summaries report means and measurement counts.

### Measurement availability

| Available observations per summary | Summaries |
|---|---:|
| 100 | 2,810 |
| 2–99 | 178 |
| 1 | 0 |
| 0 | 180 |
| **Total** | **3,168** |

Of the 1,584 paired comparisons, 1,483 had enough observations for
interval estimation. Both interval methods excluded zero in 653
comparisons.

These intervals are pointwise. No multiple-comparison adjustment
was applied. The interval counts provide exploratory evidence across
the experimental grid.

## 1. Child quantity limits

The child quantity study evaluates an unrestricted configuration and
maximum child sizes of 0, 833, 834, 1,000, 1,250, 1,350, 1,500, 9,999
and 10,000 shares.

![Fill, completion and rejection rates under child quantity limits](figures/risk-child-quantity.png)

### Selected mean fill rates

| Maximum child shares | Immediate | TWAP | POV |
|---|---:|---:|---:|
| Unrestricted | 100.00% | 100.00% | 100.00% |
| 833 | 0.00% | 0.00% | 0.00% |
| 834 | 0.00% | 100.00% | 0.00% |
| 1,250 | 0.00% | 100.00% | 5.44% |
| 1,350 | 0.00% | 100.00% | 25.81% |
| 1,500 | 0.00% | 100.00% | 93.44% |
| 9,999 | 0.00% | 100.00% | 100.00% |
| 10,000 | 100.00% | 100.00% | 100.00% |

TWAP exhibits a sharp boundary between 833 and 834 shares. Dividing
10,000 shares across 12 scheduled slices requires a maximum slice
size of 834 shares.

```text
ceil(10,000 / 12) = 834
```

Increasing the cap by one share at this boundary changes TWAP's
observed completion rate from zero to 100%.

Immediate requires permission to submit all 10,000 shares at once.
Its completion boundary therefore occurs between 9,999 and 10,000
shares.

POV responds more gradually because proposed quantities depend on
observed trading activity. At a 1,500-share cap, POV executes 93.44%
of the requested quantity on average and completes 90% of orders.

## 2. Child notional limits

The notional study applies monetary restrictions to individual child
orders. Proposed execution value depends on both quantity and the
available book prices.

![Execution outcomes under child notional limits](figures/risk-child-notional.png)

### Selected mean fill rates

| Maximum child notional | Immediate | TWAP | POV |
|---|---:|---:|---:|
| $83,300 | 0.00% | 0.00% | 0.00% |
| $83,400 | 0.00% | 0.00% | 0.00% |
| $83,500 | 0.00% | 100.00% | 0.00% |
| $125,000 | 0.00% | 100.00% | 5.44% |
| $135,000 | 0.00% | 100.00% | 25.42% |
| $150,000 | 0.00% | 100.00% | 92.58% |
| $1,000,000 | 0.00% | 100.00% | 100.00% |
| $1,001,000 | 100.00% | 100.00% | 100.00% |

At the reference price, 834 shares correspond to $83,400. That amount
does not guarantee that the proposed child can execute within the cap.
Available ask prices and depth determine the projected purchase cost.

TWAP completes every simulated order at the tested $83,500 cap.
Immediate requires sufficient notional for the entire parent quantity
and completes every order at $1,001,000.

These are observed boundaries on the selected configuration grid.
Intermediate monetary limits were not exhaustively searched.

## 3. Available cash

This study enables cash enforcement and varies the opening balance.
Each accepted execution reduces the cash available for subsequent
submissions.

![Execution outcomes under available cash restrictions](figures/risk-cash.png)

### Selected mean fill rates

| Available cash | Immediate | TWAP | POV |
|---|---:|---:|---:|
| $250,000 | 0.00% | 16.68% | 15.28% |
| $500,000 | 0.00% | 41.69% | 41.17% |
| $750,000 | 0.00% | 66.68% | 66.46% |
| $999,000 | 0.00% | 91.67% | 91.79% |
| $1,000,000 | 0.00% | 91.67% | 91.79% |
| $1,000,500 | 15.00% | 100.00% | 100.00% |
| $1,001,000 | 100.00% | 100.00% | 100.00% |

At $750,000, all strategies encounter a child rejection in every
simulation. The executed inventory differs substantially.

| Strategy | Mean fill | Mean executed notional | Mean terminal P&L |
|---|---:|---:|---:|
| Immediate | 0.000% | $0.00 | $0.00 |
| TWAP | 66.680% | $667,052.48 | -$255.82 |
| POV | 66.464% | $664,916.60 | -$276.67 |

Immediate cannot fund its proposed submission. TWAP and POV execute
several smaller submissions before the remaining cash becomes
insufficient for a subsequent child.

At $1,000,500, Immediate completes 15% of orders. Both scheduled
strategies complete all 100 simulated orders.

The results demonstrate why account-level evaluation should consider
executed quantity alongside rejection frequency.

### Interpreting shortfall under incomplete execution

At $750,000, Immediate has zero executed notional and mean shortfall
of approximately -0.110 bps. TWAP and POV report mean shortfalls of
2.453 and 2.657 bps respectively.

Immediate's measured shortfall reflects movement in the terminal
midpoint on an entirely unexecuted order. The strategy acquired no
inventory.

A lower measured shortfall can therefore accompany a failure to
achieve the intended position. Execution quality should be evaluated
together with fill rate and the trading objective.

## 4. Position and gross exposure limits

This study evaluates maximum long position and gross exposure
constraints. Position limits operate in shares. Gross exposure also
depends on the market valuation used by the risk control.

![Position and gross exposure sensitivity](figures/risk-exposure.png)

A maximum long position of 9,999 shares rejects every 10,000-share
parent. Raising the maximum to 10,000 shares permits every strategy
to complete across all simulated seeds.

Gross exposure produces a more gradual transition.

| Gross limit | Parent rejection | Immediate fill | TWAP fill | POV fill |
|---|---:|---:|---:|---:|
| $999,000 | 100% | 0.00% | 0.00% | 0.00% |
| $999,900 | 78% | 22.00% | 20.67% | 20.50% |
| $1,000,000 | 42% | 58.00% | 55.67% | 55.38% |
| $1,000,100 | 15% | 85.00% | 84.42% | 83.67% |
| $1,001,000 | 0% | 100.00% | 100.00% | 100.00% |

At a gross limit of $1,000,000, all strategies have the same 42%
parent rejection rate because the initial decision uses the matched
arrival conditions.

| Strategy | Completed | Parent rejected | Child rejected |
|---|---:|---:|---:|
| Immediate | 58% | 42% | 0% |
| TWAP | 30% | 42% | 28% |
| POV | 27% | 42% | 31% |

Later checks can reject scheduled children as the market evolves.
An accepted parent therefore provides no guarantee that every
subsequent submission will remain within the configured exposure limit.

## 5. Combined controls

The combined study evaluates all eight enabled and disabled
combinations of three controls.

| Control | Enabled configuration |
|---|---:|
| Maximum child size | 1,350 shares |
| Cash enforcement | $750,000 opening cash |
| Maximum gross exposure | $1,000,000 |

The opening cash balance is held at $750,000 across the combined
study. The cash flag determines whether the balance constrains trading.

![Execution outcomes for eight combinations of risk controls](figures/risk-combined.png)

### Mean fill rates

| Enabled controls | Immediate | TWAP | POV |
|---|---:|---:|---:|
| None | 100.00% | 100.00% | 100.00% |
| Gross | 58.00% | 55.67% | 55.38% |
| Cash | 0.00% | 66.68% | 66.46% |
| Cash + Gross | 0.00% | 38.67% | 38.51% |
| Size | 0.00% | 100.00% | 25.81% |
| Size + Gross | 0.00% | 55.67% | 14.06% |
| Size + Cash | 0.00% | 66.68% | 24.31% |
| Size + Cash + Gross | 0.00% | 38.67% | 13.54% |

With cash and gross controls enabled, POV executes 38.5079% of the
requested quantity on average. Adding the child size restriction
reduces that figure to 13.5418%, a decrease of approximately 24.97
percentage points.

TWAP remains at 38.6744% in both configurations. Its scheduled
quantities already satisfy the 1,350-share cap.

The incremental effect of a control depends on the submission policy
and the controls already enabled. These comparisons are descriptive
contrasts between configurations. The reported paired strategy
intervals do not estimate cross-configuration interaction effects.

## Unrestricted execution cost comparison

The unrestricted reference provides a comparison where all three
strategies complete every simulated order.

| Strategy | Fill | Mean shortfall | Mean terminal P&L |
|---|---:|---:|---:|
| Immediate | 100% | 5.312 bps | -$541.68 |
| TWAP | 100% | 3.721 bps | -$382.63 |
| POV | 100% | 4.045 bps | -$414.99 |

TWAP produces the lowest mean implementation shortfall in this
configuration. With complete execution, the opportunity cost component
is zero.

![Matched unrestricted implementation shortfall differences](figures/risk-paired.png)

### Paired differences in basis points

| Comparison | Mean | Student t 95% CI | Bootstrap 95% CI |
|---|---:|---:|---:|
| Immediate − TWAP | 1.590 | [1.520, 1.661] | [1.520, 1.662] |
| Immediate − POV | 1.267 | [1.194, 1.340] | [1.196, 1.338] |
| TWAP − POV | -0.324 | [-0.352, -0.295] | [-0.352, -0.295] |

Each comparison contains 100 matched seeds. Positive differences
indicate higher measured cost for the first strategy.

Both interval methods exclude zero for all three unrestricted
comparisons. The observed ordering applies to this simulated market,
execution horizon and order size.

## Validation and reproducibility

The C++ exporter produces one observation for each combination of
study, configuration, seed and execution strategy.

The independent Python validator checks the experimental grid,
quantity conservation, rejection decisions, execution accounting,
portfolio valuation and financial measurements before statistical
analysis.

Repeated exports and statistical analyses produced byte-for-byte
identical CSV files in the reference environment. The six figures
also matched across independent rendering runs in that environment.

### Reference checksums

| Dataset | SHA-256 |
|---|---|
| Observations | `e70914c79b87f8b41599dde53ce8ea19ebc1dbfd18343a9cd71519a8aa4656f9` |
| Statistical analysis | `dd781ac6b3e83e8e84b67057f5c2577aafd6c410bcb143de38a6ff15d38276fe` |

Floating-point calculations and rendering can vary across toolchains,
numerical library versions and font environments.

### Reproduction

Run the following commands from the repository root with the project's
Python analysis environment activated and CMake dependencies installed.

```bash
cmake -S . -B build-risk-release -DCMAKE_BUILD_TYPE=Release

cmake --build build-risk-release \
    --target riskbook_risk_export \
    --parallel 2

export RISK_RESEARCH="$(mktemp -d)"

./build-risk-release/riskbook_risk_export --all \
    > "$RISK_RESEARCH/risk-observations.csv"

python scripts/validate_risk.py \
    "$RISK_RESEARCH/risk-observations.csv"

python scripts/analyze_risk.py \
    "$RISK_RESEARCH/risk-observations.csv" \
    "$RISK_RESEARCH/risk-analysis.csv" \
    --seed 53616 \
    --draws 5000

python scripts/plot_risk.py \
    "$RISK_RESEARCH/risk-analysis.csv" \
    "$RISK_RESEARCH/figures"

sha256sum \
    "$RISK_RESEARCH/risk-observations.csv" \
    "$RISK_RESEARCH/risk-analysis.csv"
```

Expected outputs include 14,400 validated observations, 3,168
statistical summaries and six PNG figures.

Run the dedicated Python regression tests with the following command.

```bash
python -m unittest discover \
    -s scripts \
    -p "test_*risk.py" \
    -v
```

### Implementation references

- [Experiment exporter](../app/export_risk.cpp)
- [Independent validation](../scripts/validate_risk.py)
- [Statistical analysis](../scripts/analyze_risk.py)
- [Research figures](../scripts/plot_risk.py)
- [Validation tests](../scripts/test_validate_risk.py)
- [Statistical tests](../scripts/test_analyze_risk.py)
- [Visualization tests](../scripts/test_plot_risk.py)

## Limitations

- The experiment uses a synthetic single-asset order book and buy-side
  parent orders.
- Each configuration uses one order size and a fixed execution horizon.
- The selected thresholds deliberately emphasize boundary behavior.
- Strategy comparisons use 100 simulation seeds per configuration.
- Financial metrics can have different sample populations when one
  strategy is rejected or receives no fills.
- Matching seeds controls initial conditions but does not guarantee
  identical subsequent market states after strategy submissions.
- Pointwise confidence intervals do not control the family-wise error
  rate across all tested configurations.
- Terminal P&L depends on acquired exposure. Smaller losses can result
  from acquiring fewer shares.
- The experiment does not establish performance in live markets or
  across alternative market models.

## Conclusions

Execution scheduling determines how a parent order encounters
pre-trade risk controls. A fixed child size boundary can allow TWAP
to complete an order that Immediate cannot submit. A cash restriction
can permit substantial partial execution even when every simulation
ends with a rejection.

Parent admission and subsequent child acceptance capture different
parts of the execution process. Evaluating both alongside fill rate,
executed notional and implementation shortfall provides a more complete
account of the consequences of each risk configuration.

The experiment also shows why strategy comparisons should report
measurement availability and acquired exposure. A low cost or small
terminal loss has limited meaning when a strategy fails to obtain
the intended position.
