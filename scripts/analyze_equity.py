"""Matched portfolio outcomes. Positive differences mean higher values for the first strategy."""

import argparse
import csv
import itertools
import statistics
import sys
from decimal import Decimal
from pathlib import Path

from scipy.stats import t

import validate_equity as validation


def estimate(values):
    """Mean and pointwise 95% Student t interval over independent simulation seeds."""
    n = len(values)
    if not n:
        return None, None, None
    mean = statistics.mean(values)
    if n == 1:
        return mean, None, None
    radius = float(t.ppf(0.975, n - 1)) * statistics.stdev(values) / n**0.5
    return mean, mean - radius, mean + radius


def metrics(row):
    def scale(key, factor):
        value = row[key]
        return None if value is None else float(value * factor)

    return {
        "max_drawdown_usd": scale("max_drawdown_cents", Decimal("0.01")),
        "max_drawdown_bps": scale("max_drawdown_fraction", 10000),
        "terminal_pnl_usd": scale("total_pnl_cents", Decimal("0.01")),
        "fill_pct": scale("fill_rate", 100),
        "completion_pct": 100.0 if row["unfilled"] == 0 else 0.0,
        "coverage_pct": scale("coverage", 100),
        "completed_episodes": float(row["completed_episodes"]),
        "open_at_last_mark_pct": 100.0 if row["open_age_seconds"] is not None else 0.0,
        "open_age_seconds": scale("open_age_seconds", 1),
        "longest_completed_seconds": scale("longest_completed_seconds", 1),
    }


def matched(first, second):
    """Match by seed before subtraction. Never substitute zero for an unavailable value."""
    if first.keys() != second.keys():
        raise ValueError("Mismatched seed sets")
    return [first[k] - second[k] for k in sorted(first)
            if first[k] is not None and second[k] is not None]


def analyze(directory, seeds, intervals, side, shares, output):
    validation.validate(directory, seeds, intervals, side, shares)
    strategies = validation.STRATEGIES
    data = {name: {} for name in strategies}
    for row in validation.read(directory / "risk.csv", validation.RISK):
        data[row["strategy"]][int(row["seed"])] = metrics(row)

    writer = csv.writer(output, lineterminator="\n")
    writer.writerow(["side", "shares", "intervals", "seeds", "metric", "first", "second",
                     "n", "mean", "ci95_low", "ci95_high"])

    def emit(metric, first, second, values):
        # Report binary rates descriptively. A t interval can collapse at 0% or 100%.
        if metric in ("completion_pct", "open_at_last_mark_pct"):
            stats = (statistics.mean(values), None, None)
        else:
            stats = estimate(values)
        writer.writerow([side, shares, intervals, seeds, metric, first, second, len(values),
                         *("" if x is None else format(x, ".12g") for x in stats)])

    for metric in data[strategies[0]][1]:
        series = {}
        for name in strategies:
            series[name] = {seed: item[metric] for seed, item in data[name].items()}
            emit(metric, name, "", [x for x in series[name].values() if x is not None])
        for first, second in itertools.combinations(strategies, 2):
            emit(metric, first, second, matched(series[first], series[second]))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    parser.add_argument("--seeds", type=int, default=100)
    parser.add_argument("--intervals", type=int, default=120)
    parser.add_argument("--side", choices=("buy", "sell"), default="buy")
    parser.add_argument("--shares", type=int, default=10000)
    analyze(**vars(parser.parse_args()), output=sys.stdout)
