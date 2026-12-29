# Equity history and drawdown

Measurement conventions and simulation results for the single-asset [portfolio accounting](portfolio-accounting.md) engine.

## What the history measures

A snapshot answers how much an account is worth at one instant. A history records
how far its observed equity falls from an earlier high and when it regains that high.
Each history belongs to one continuous account, strategy and simulation path with
fixed opening capital and no external deposits or withdrawals. Start a new history
after a reset. Never join independent seeds or substitute one strategy's marks
for another's.

## Observations

- Pair a finite, nonnegative simulation time in seconds with a value copy of
  PortfolioSnapshot. Require strictly increasing times, even for missing marks.
  Consolidate events at the same time before sampling.
- Record opening equity before the first trade at a distinct time when available.
  If the first sample is already invested, start at its observed equity. Never
  insert an assumed peak equal to initial cash.
- Use only fills and quotes available by the sample time. A terminal report can
  supply an endpoint. Measuring within a report requires sampling during simulation.
  Document the sampling schedule alongside results.
- Keep monetary values in cents with fractional precision for marks and equity.
  For a flat account equity equals cash. Otherwise equity equals cash plus signed
  shares times the mark. Read equity from the snapshot. Execution shortfall and
  unfilled quantities generate no additional cash flows.
- Reject invalid time, inconsistent opening capital, nonfinite present equity
  and nonfinite arithmetic results before publishing any change to history.
  Earlier observations must remain unchanged.

## Running calculations

For each measurable equity E, update the high-water mark H to the greater of
the prior peak and E. Initialize H with the first measurable E.

| Quantity | Definition |
| --- | --- |
| Absolute drawdown | H − E in cents |
| Relative drawdown | (H − E) / H when H > 0, otherwise unavailable |
| Percentage display | 100 times relative drawdown |
| Recovery | First subsequent measurable E at or above the episode peak |

Use unrounded values for comparisons. A zero or negative peak still supports
absolute drawdown. A positive peak followed by negative equity can produce a
drawdown above 100%. Track the largest absolute and relative declines separately,
retaining the earliest occurrence of each tied maximum and its associated peak.
A valid series with no decline has zero absolute drawdown. A metric with no
eligible observations has no maximum.

## Episodes and gaps

An equal high refreshes the peak time. The first lower observation opens an
episode anchored at the last high. Keep the earliest minimum on a tied trough.
On recovery, close the episode before updating the peak time. Measure elapsed
seconds from peak to trough and from peak to recovery. For an open episode
report elapsed time through the last measurable sample and leave recovery absent.
Keep the longest completed duration separate from open episode age.

Retain missing observations and count them. Leave their equity and current
drawdowns unavailable. Preserve prior peak and episode state without filling in
prices. A later observed recovery gives a detection time. The actual crossing
may have occurred earlier. Flag gaps spanning an episode and report sample
coverage. Empty and entirely unpriced histories have no observed peak or episode.

## Worked example

Amounts below are in cents. Percentages are rounded for display.

| Seconds | Equity | Peak | Decline | Drawdown |
| ---: | ---: | ---: | ---: | ---: |
| 0 | 10000 | 10000 | 0 | 0% |
| 5 | 12000 | 12000 | 0 | 0% |
| 8 | 12000 | 12000 | 0 | 0% |
| 12 | 9000 | 12000 | 3000 | 25% |
| 15 | unavailable | 12000 | unavailable | unavailable |
| 20 | 12000 | 12000 | 0 | 0% |
| 25 | 20000 | 20000 | 0 | 0% |
| 30 | 16000 | 20000 | 4000 | 20% |

The first episode took 4 seconds to reach its trough and 12 seconds to observed
recovery, with one missing sample. The second remains open after 5 seconds.
The largest cash decline was 4000 cents at 30 seconds. The largest percentage
decline was 25% at 12 seconds.

## Accounting checks

Replay the example and check every prefix against an independent calculation.
Cover empty histories, repeated peaks and troughs, missing opening and terminal
marks, flat accounts, shorts, fractional cents, negative equity and rejected
appends. Verify that each strategy's final observation reconciles to its ledger
and that enabling sampling preserves execution results and existing CSV outputs.

## Portfolio risk during execution

![Baseline drawdown, large-order fills, sampling and side differences](figures/equity_overview.png)

For 10,000-share buys, all three strategies filled every order. TWAP had
the lowest mean observed maximum drawdown. For 50,000-share buys, POV
had the lowest observed mean maximum drawdown but filled only 31.3% of
the requested quantity on average. The strategies took on very different
positions. A smaller decline alone does not establish better execution.

### Experimental design

The size study uses nine order sizes from 100 to 50,000 shares, two sides,
three strategies and 100 matched simulation seeds per setting. This produces
5,400 strategy paths. Reusing a seed across strategies supports paired
comparisons. The paths can diverge as each strategy changes the book.

Each account starts with $2 million. The export records opening equity,
then 121 observations from simulation second 60 through 180 inclusive.
Plots measure elapsed execution time from second 60. The opening observation
still contributes to the high-water mark. The one-second study therefore
contains 658,800 history rows. Sampling sensitivity reuses the 10,000-share
buy setting and should not be counted as independent replication.

### Baseline and inventory

| Strategy | Mean maximum drawdown for 10,000-share buys | Mean fill for 50,000-share buys | Mean inventory as % of 50,000 shares |
|---|---:|---:|---:|
| Immediate | $746.18 | 56.1% | 56.1% |
| TWAP | $538.76 | 100.0% | 54.2% |
| POV | $604.17 | 31.3% | 14.3% |

At each second, the path chart averages the drawdowns measured against
each account's own peak. The maximum drawdown comparison instead takes
each path's maximum first. Different accounts can reach their troughs at
different times. For 10,000-share buys, Immediate exceeded TWAP by $207.42
on average and POV exceeded TWAP by $65.41.

![Mean inventory and drawdown at each execution second](figures/equity_baseline_paths.png)

![Maximum drawdown and seed-paired differences for the baseline](figures/equity_baseline_drawdown.png)

Time-weighted inventory sums absolute post-trade shares held over the
120 one-second intervals and divides by 120 times the requested quantity.
The terminal fill contributes to final inventory but has no holding time.
Fill measures the executed fraction. Completion requires every share.

At 25,000 shares, 9 Immediate buy paths and 10 Immediate sell paths had
missing valuations. At 50,000 shares, all Immediate paths on both sides
had gaps. An observed maximum can miss a deeper decline during a gap.
POV completed no orders at either of these sizes on either side.

![Observed maximum drawdown by order size and side](figures/equity_sizes_drawdown.png)

![Time-weighted inventory and final fills](figures/equity_sizes_exposure.png)

### Sampling and direction

For the same 10,000-share buy setting, measuring TWAP every ten seconds
gave $395.13 in mean maximum drawdown versus $565.49 every quarter second.
The $170.35 paired reduction uses unrounded estimates. The finest tested
grid can still miss intrainterval movements. The displayed intervals are
equally spaced categories, so line slopes do not measure change per second.

![Mean drawdowns and reductions from the quarter-second grid](figures/equity_sampling.png)

For each strategy and size, subtract the sell result from the buy result
within seed. None of the 27 maximum dollar drawdown tests reached the 5%
threshold after Holm adjustment. This does not establish buy–sell equivalence.
The two panels use different vertical scales.

![Buy minus sell estimates with paired intervals](figures/equity_sides.png)

### Interpreting the paired comparisons

For each side and size, compare the three strategy pairs using the first
strategy's maximum dollar drawdown minus the second's within each seed.
The primary analysis includes partial fills and uses available marks.
Two-sided paired t tests with Holm adjustment across 54 comparisons
detected differences in 46 at the 5% level. The 27 directional tests form
a separate family. Pointwise 95% intervals do not provide simultaneous
coverage across all settings.

The robustness analysis also computes medians, Student's t intervals,
percentile intervals from 10,000 resamples of paired differences (PCG64
seed 53616) and the range of means after omitting one pair at a time.
The two sensitivity subsets answer separate questions. Joint completion
requires both orders to fill. Gap-free coverage requires both histories
to have all marks. Empty subsets have no estimate.

| Pairs retained per comparison | All pairs | Jointly completed | Gap-free |
|---|---:|---:|---:|
| 100 | 54 | 42 | 46 |
| 1 to 99 | 0 | 2 | 4 |
| 0 | 0 | 10 | 4 |

![Adjusted strategy comparisons and coverage counts](figures/equity_robustness.png)

For 50,000-share buys, the Immediate versus TWAP cell reads 0 / 0.
All 100 matched pairs enter the primary test, yet none qualify for
either sensitivity subset. At the same size, TWAP versus POV reads
0 / 100 because every pair has full valuation coverage even though
POV never completed. These results describe the synthetic market and
its valuation rules. They cannot establish executable liquidation prices
or a strategy ranking at equal exposure.

## Reproduce the figures

Run from the repository root in Bash with CMake, a C++20 compiler, GNU
coreutils and a Python environment containing NumPy, SciPy and Matplotlib.
The following commands use a single-configuration Linux build.

```bash
cmake -S . -B build-equity -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF
cmake --build build-equity --target riskbook_equity_export --parallel 2
bash scripts/reproduce_equity.sh ./build-equity/riskbook_equity_export
```

The script prints a fresh temporary directory and leaves tracked figures
untouched. Each order-size folder contains equity.csv and risk.csv.
The exposure directory contains path-level measurements, group summaries
and paired differences. The analysis directory contains the directional
and robustness tables. The sampling directory contains the six grids.
The figures directory holds eight PNG and eight SVG files.

The script checks the order-size manifests, reconciles comparisons and
checks row counts, PNG signatures and SVG document roots. To verify the
generated files later, run `sha256sum --check SHA256SUMS` inside the
printed directory. A manifest checks integrity against that run. Compare
the manifests from two fresh runs to test repeatability. Compiler, numerical
library, font and rendering differences can change file hashes across systems.
