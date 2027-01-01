"""Summarize pre-trade risk outcomes and strategy differences by matched seed.

Differences are first strategy minus second. Rate differences are percentage
points. Execution cost uses filled orders. Shortfall and terminal P&L use
admitted orders. A pair contributes only when both values are available.
Intervals are pointwise and describe variation across simulated seeds.
"""

import argparse
import csv
from itertools import combinations
from pathlib import Path

import numpy as np
from scipy.stats import t

from validate_risk import STRATEGIES, design, validate

METRICS = (
    "fill_pct", "completion_pct", "zero_fill_pct", "partial_fill_pct",
    "parent_rejection_pct", "child_rejection_pct", "executed_notional_usd",
    "execution_cost_bps", "opportunity_cost_bps", "shortfall_bps", "terminal_pnl_usd",
)


def measure(row):
    def optional(field, scale=1):
        return float(row[field]) * scale if row[field] else np.nan

    outcome = row["outcome"]
    return (
        100 * float(row["fill_rate"]),
        100 * (outcome == "completed"),
        100 * (row["executed_quantity"] == "0"),
        100 * (int(row["executed_quantity"]) > 0 and int(row["remaining_quantity"]) > 0),
        100 * (outcome == "parent_rejected"),
        100 * (outcome == "child_rejected"),
        int(row["executed_notional_cents"]) / 100,
        optional("execution_cost_bps"),
        optional("opportunity_cost_bps"),
        optional("shortfall_bps"),
        optional("total_pnl_cents", 0.01),
    )


def estimate(values, rng, draws):
    n = len(values)
    if n == 0:
        return n, None, None, None, None, None
    mean = values.mean()
    if n == 1:
        return n, mean, None, None, None, None

    t_low = t_high = bootstrap_low = bootstrap_high = None
    if rng is not None:
        if np.all(values == values[0]):
            return n, mean, mean, mean, mean, mean
        radius = t.ppf(0.975, n - 1) * values.std(ddof=1) / np.sqrt(n)
        t_low, t_high = mean - radius, mean + radius
        # Batch resampling to keep memory bounded even with a large --draws.
        bootstrap_means = np.empty(draws)
        for start in range(0, draws, 1000):
            batch = bootstrap_means[start:start + 1000]
            batch[:] = values[rng.integers(n, size=(len(batch), n))].mean(axis=1)
        bootstrap_low, bootstrap_high = np.percentile(bootstrap_means, [2.5, 97.5])
    return n, mean, t_low, t_high, bootstrap_low, bootstrap_high


def summarize(source, seed, draws):
    with source.open(newline="", encoding="utf-8") as stream:
        validate(stream)
        stream.seek(0)
        observations = list(csv.DictReader(stream))

    groups = {}
    for row in observations:
        key = row["study"], row["setting"], row["strategy"]
        groups.setdefault(key, {})[int(row["seed"])] = measure(row)

    rng = np.random.Generator(np.random.PCG64(seed))
    for study, setting, _ in design():
        series = {}
        for strategy in STRATEGIES:
            by_seed = groups[study, setting, strategy]
            series[strategy] = np.asarray([by_seed[s] for s in sorted(by_seed)])
        for index, metric in enumerate(METRICS):
            for strategy, data in series.items():
                values = data[:, index]
                stats = estimate(values[np.isfinite(values)], None, draws)
                yield study, setting, metric, strategy, "", *stats
            for first, second in combinations(STRATEGIES, 2):
                a, b = series[first][:, index], series[second][:, index]
                available = np.isfinite(a) & np.isfinite(b)
                stats = estimate(a[available] - b[available], rng, draws)
                yield study, setting, metric, first, second, *stats


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("input", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--seed", type=int, default=53616)
    parser.add_argument("--draws", type=int, default=5000)
    args = parser.parse_args()
    if args.seed < 0 or args.draws < 100:
        parser.error("--seed must be nonnegative and --draws must be at least 100")

    rows = list(summarize(args.input, args.seed, args.draws))
    with args.output.open("x", newline="", encoding="utf-8") as stream:
        writer = csv.writer(stream, lineterminator="\n")
        writer.writerow(("study", "setting", "metric", "first", "second",
                         "n", "mean", "t_ci95_low", "t_ci95_high",
                         "bootstrap_ci95_low", "bootstrap_ci95_high"))
        writer.writerows(rows)
    print(f"Wrote {len(rows):,} rows to {args.output}")


if __name__ == "__main__":
    main()
