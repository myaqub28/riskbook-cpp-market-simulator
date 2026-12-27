# Implementation shortfall and partial fills

What does a low trading cost mean when most of the order remains unfilled? In RiskBook's 50,000-share experiment, POV recorded the lowest mean shortfall at 2.29 basis points (bps), but filled only 31.3% of the requested shares. TWAP filled every order at 5.39 bps. Charging an additional 5 bps on the unfilled portion raises POV's mean to 5.73 bps and leaves TWAP unchanged.

This study extends the [completed-order comparisons](pov-execution-research.md) by valuing shares still outstanding at the end of the simulation. The residual charge is a separate hypothetical stress test.

![Baseline costs, selection effects, large-order fill rates and sensitivity to residual valuation](figures/shortfall_overview.png)

## What the simulator measures

Let $Q$ be the requested shares, $q$ the executed shares, $A$ the arrival midpoint, $P$ the volume-weighted execution price and $T$ the terminal midpoint. Prices are dollars per share. The direction $s$ is +1 for a buy and −1 for a sell. The five studies here use buys.

| Component | Calculation | Interpretation |
| --- | --- | --- |
| Execution cost in dollars | $E = s q(P-A)$ | Price paid or received relative to arrival |
| Opportunity cost in dollars | $O = s(Q-q)(T-A)$ | Signed price movement on the residual |
| Total shortfall in bps | $10{,}000(E+O)/(QA)$ | Cost relative to the entire parent order at arrival |

Both chart contributions use the same full-order denominator. If an order fills 60% at a cost of 4 bps on executed shares and the residual moves adversely by 2 bps, total shortfall is $0.6(4)+0.4(2)=3.2$ bps. A favorable residual move reduces shortfall. The terminal midpoint is a valuation mark, with no guarantee that the residual could trade there.

[ExecutionMetrics.cpp](../src/ExecutionMetrics.cpp) sets opportunity cost to zero on completion, even if the terminal quote is missing. Zero fills contribute zero execution dollars. An outstanding residual needs both midpoints. When a required price is missing, the corresponding shortfall remains unavailable.

## Experiment design and coverage

The baseline uses a 60-second warm-up, a 120-second execution horizon, 100 background events per second, 10,000 shares, 12 TWAP slices, 12 POV observations and a 10% target relative to external traded volume. Each setting uses the same 100 seed identifiers across Immediate, TWAP and POV.

| Study | Settings | Strategy observations |
| --- | ---: | ---: |
| Baseline | 1 | 300 |
| POV participation, 1% to 25% | 9 | 2,700 |
| Participation boundary, 6.0% to 7.5% in 0.1 percentage point steps | 16 | 4,800 |
| Parent size, 100 to 50,000 shares | 9 | 2,700 |
| Five arrival rates crossed with five durations | 25 | 7,500 |
| Total | 60 | 18,000 |

Settings overlap across studies. The counts describe the experimental grid and do not represent 60 independent market regimes.

Of 18,000 orders, 13,475 completed and 17,982 had measurable shortfall (99.90%). All 18 missing terminal midpoints occurred for TWAP in the market activity study.

| Events per second | Seconds | Measurable TWAP orders out of 100 |
| ---: | ---: | ---: |
| 10 | 15 | 88 |
| 10 | 30 | 96 |
| 25 | 15 | 98 |

Fill rates average the fraction executed across all orders. Completion rates count only orders filled in full. Shortfall means use measurable observations. Pairwise differences use seeds measurable for both strategies. Three-way rankings require common measurable seeds across all three. Consequently, subtracting two separately reported means can give a different result from the paired estimate. Missing marks cluster in thin markets, so comparisons there may be sensitive to which seeds remain.

## Findings

### When all orders complete

At baseline, each strategy completed all 100 orders. Shortfall therefore equals execution cost. TWAP averaged 3.72 bps, POV 4.04 bps and Immediate 5.31 bps. Across matched seeds TWAP averaged 1.590 bps less than Immediate and 0.324 bps less than POV. Differences use unrounded observations.

![Baseline shortfall and matched differences with 95% intervals](figures/shortfall_baseline.png)

### When completion determines which seeds enter the comparison

At a 6.4% target, 49 of 100 matched TWAP–POV pairs completed jointly. Mean TWAP minus POV shortfall was −0.0067 bps among those 49 pairs and +0.0272 bps across all 100. The difference changed by +0.0339 bps. The two estimates answer different questions because the completed subset excludes seeds where POV ran out of capacity.

The mean changed sign at each tested target from 6.1% through 6.5%. At 6.1% only two pairs completed jointly. At 6.8% all 100 POV orders completed for the first time on this grid. Neither the sign changes nor the observed completion threshold establish a general strategy advantage.

![Joint completion counts and bootstrap intervals for changes in the paired mean](figures/shortfall_selection.png)

See the [full target sweep](figures/shortfall_participation.png) and [fine boundary grid](figures/shortfall_boundary.png).

### When order size exceeds execution capacity

| Shares | Strategy | Mean fill | Mean shortfall (bps) |
| ---: | --- | ---: | ---: |
| 25,000 | Immediate | 99.6% | 6.98 |
| 25,000 | TWAP | 100.0% | 4.51 |
| 25,000 | POV | 62.5% | 3.10 |
| 50,000 | Immediate | 56.1% | 4.06 |
| 50,000 | TWAP | 100.0% | 5.39 |
| 50,000 | POV | 31.3% | 2.29 |

POV executed about 15,635 shares on average at both sizes. Doubling the parent size roughly halved the weight of executed shares in the shortfall calculation. At 50,000 shares the opportunity contribution was +1.020 bps for POV and −0.052 bps for Immediate. A lower total can reflect smaller exposure to execution costs.

![Execution and opportunity contributions alongside fill rates](figures/shortfall_components.png)

[View all nine parent sizes](figures/shortfall_order_size.png).

### When market activity changes

At 50 events per second, increasing duration from 15 to 240 seconds lifted POV mean fill from 9.6% to 100%. Over the same range its mean shortfall rose from 0.88 to 4.16 bps. TWAP maintained full fills and its mean fell from 5.37 to 3.83 bps. At 15 seconds the strategies acquired very different quantities. At 240 seconds both completed every order.

![Shortfall and fill rates by arrival rate and duration](figures/shortfall_activity.png)

[Compare paired differences across the grid](figures/shortfall_activity_pairs.png). Positive values favor the second strategy on measured shortfall.

### How much does the residual mark matter?

The reported scenario uses each strategy's own terminal midpoint. The shared scenario uses the median of the three terminal midpoints for each seed. Zero drift values residual shares at arrival. The stress scenario adds $5(Q-q)/Q$ bps to reported shortfall, holding executions fixed.

| Valuation | Immediate lowest | TWAP lowest | POV lowest |
| --- | ---: | ---: | ---: |
| Reported | 0 | 28 | 32 |
| Shared median | 0 | 28 | 32 |
| Zero drift | 0 | 28 | 32 |
| Reported plus 5 bps on residual | 0 | 54 | 6 |

The stress changed the lowest mean in 26 settings. For 50,000 shares, TWAP and POV break even at approximately 4.50 bps of additional cost per unfilled share, calculated from unrounded means and fill fractions. The exercise does not simulate a catch-up trade or estimate its market impact.

![Rank counts and the 50,000-share break-even calculation](figures/shortfall_benchmarks.png)

## Statistical interpretation

- Means use pointwise 95% Student's t intervals. Completion and shortfall coverage use Wilson intervals. A paired interval uses within-seed differences.
- The selection analysis subtracts the jointly completed mean difference from the available-pair mean difference. It resamples whole seed pairs 10,000 times with seed 42 and recomputes both estimates together. The percentile interval conditions on a defined contrast. At 6.1%, 8,644 draws contained a completed pair. Treat this interval cautiously given the two original completions.
- Sensitivity estimates compare adjacent settings on matched seeds. The duration-by-rate interaction subtracts the duration change at the lower rate from the duration change at the higher rate. Financial contrasts require measurable values at every participating corner. Fill and completion changes use all matched seeds.
- Intervals are pointwise across many comparisons. The synthetic order flow, horizon and residual valuation limit generalization. A mandate to finish the order requires considering completion separately from mean shortfall.

## Reproduce from the repository root

Use Bash with the [project build prerequisites](../README.md) and an activated Python environment. The commands write standard and expanded CSVs to separate build directories. Use a fresh build directory or preserve any previous results there first.

```bash
(
set -e
python -m pip install -r benchmarks/requirements.txt
cmake -S . -B build-clean-release -DCMAKE_BUILD_TYPE=Release
cmake --build build-clean-release --target riskbook_strategy_experiments --parallel 2
exe=build-clean-release/riskbook_strategy_experiments
mkdir -p build-clean-release/{shortfall-reference,shortfall-expanded}
for study in baseline participation boundary order-size market-activity; do
    case "$study" in
        boundary) file=strategy_participation_boundary.csv ;;
        *) file="strategy_${study//-/_}.csv" ;;
    esac
    "$exe" "build-clean-release/shortfall-reference/$file" "$study"
    "$exe" "build-clean-release/shortfall-expanded/$file" "$study" --shortfall
done
)
```

The standard export has 22 columns. The expanded export appends the terminal midpoint, opportunity cost in dollars and bps, and implementation shortfall in dollars and bps. The [validator](../scripts/validate_strategy_shortfall.py) checks the original fields against the standard export and recomputes financial relationships with decimal arithmetic.

Run the following after both exports succeed. The plot directory keeps review copies separate from tracked figures.

```bash
(
set -e
python scripts/validate_strategy_shortfall.py
python scripts/analyze_strategy_shortfall.py
python scripts/analyze_shortfall_pairs.py
python scripts/check_shortfall_pairs.py
python scripts/analyze_shortfall_sensitivity.py
python scripts/check_shortfall_sensitivity.py
python scripts/analyze_shortfall_selection.py
python scripts/analyze_shortfall_benchmarks.py
for plot in baseline participation order_size market_activity selection benchmarks overview; do
    python "scripts/plot_shortfall_${plot}.py" --output-directory build-clean-release/shortfall-figures
done
)
```

The analysis writes six CSVs under `build-clean-release/shortfall-analysis/`.

| Output | Use |
| --- | --- |
| `strategy_summary.csv` | Coverage, fills, shortfall distributions and contributions |
| `pair_summary.csv` | Matched differences between strategies |
| `sensitivity_summary.csv` | Adjacent changes and market activity interactions |
| `common_rankings.csv` | Rankings on comparable seeds |
| `selection_summary.csv` | Effect of restricting comparisons to completed pairs |
| `benchmark_summary.csv` | Residual valuation scenarios and ranks |

Seven plotting scripts produce ten PNG and ten SVG files. To refresh tracked figures, omit the plot loop's `--output-directory` argument. Review the resulting changes before committing.
