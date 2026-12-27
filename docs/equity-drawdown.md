# Equity history and drawdown

Design specification for the single-asset [portfolio accounting](portfolio-accounting.md) engine.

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

## Verification plan

Replay the example and check every prefix against an independent calculation.
Cover empty histories, repeated peaks and troughs, missing opening and terminal
marks, flat accounts, shorts, fractional cents, negative equity and rejected
appends. Verify that each strategy's final observation reconciles to its ledger
and that enabling sampling preserves execution results and existing CSV outputs.
