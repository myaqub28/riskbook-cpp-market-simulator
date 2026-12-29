"""Seed-paired sensitivity checks for sampled maximum dollar drawdown."""

import argparse
import csv
import math
from itertools import combinations, product
from pathlib import Path

import numpy as np
from scipy.stats import t

from compare_equity_sides import holm
from run_equity_sizes import SIZES, STRATEGIES

SIDES = ("buy", "sell")
SUBSETS = ("all", "jointly_completed", "gap_free")
SEED = 53616
DRAWS = 10000


def load(path):
    data = {}
    with path.open(newline="", encoding="utf-8") as stream:
        for row in csv.DictReader(stream):
            size = int(row["shares"])
            key = row["side"], size, row["strategy"], int(row["seed"])
            loss = float(row["max_drawdown_usd"])
            missing = int(row["missing"])
            qty = int(row["executed"])
            complete = int(row["complete"])
            if (key in data or not math.isfinite(loss) or loss < 0 or not 0 <= missing < 122
                    or not 0 <= qty <= size or complete != int(qty == size)):
                raise ValueError(f"Invalid or duplicate path {key}")
            data[key] = loss, complete, missing
    if data.keys() != set(product(SIDES, SIZES, STRATEGIES, range(1, 101))):
        raise ValueError("Expected exactly 100 matched seeds per configuration")
    return data


def differences(data, side, size, first, second, subset):
    values = []
    for seed in range(1, 101):
        a, b = (data[side, size, name, seed] for name in (first, second))
        if subset == "jointly_completed" and not (a[1] and b[1]):
            continue
        if subset == "gap_free" and (a[2] or b[2]):
            continue
        values.append(a[0] - b[0])
    return np.asarray(values, dtype=float)


def estimate(values):
    n = len(values)
    result = dict(pairs=n, mean_usd=None, median_usd=None, t_low=None, t_high=None,
                  bootstrap_low=None, bootstrap_high=None, loo_min=None, loo_max=None)
    if not n:
        return result
    mean = float(values.mean())
    result.update(mean_usd=mean, median_usd=float(np.median(values)))
    if n == 1:
        return result
    # Reuse the same index stream for equal-sized ordered samples.
    rng = np.random.Generator(np.random.PCG64(SEED))
    means = values[rng.integers(n, size=(DRAWS, n))].mean(axis=1)
    low, high = np.percentile(means, [2.5, 97.5])
    radius = t.ppf(0.975, n - 1) * values.std(ddof=1) / math.sqrt(n)
    omitted = (values.sum() - values) / (n - 1)
    result.update(t_low=mean-radius, t_high=mean+radius, bootstrap_low=low,
                  bootstrap_high=high, loo_min=omitted.min(), loo_max=omitted.max())
    return result


def run(directory, output):
    data = load(directory / "paths.csv")
    with (directory / "paired.csv").open(newline="", encoding="utf-8") as stream:
        prior = list(csv.DictReader(stream))
    previous = {(r["side"], int(r["shares"]), r["first"], r["second"], r["subset"]): r
                for r in prior}
    if len(previous) != 108 or len(prior) != 108:
        raise ValueError("Expected 108 distinct earlier comparisons")
    rows = []
    for side, size in product(SIDES, SIZES):
        for first, second in combinations(STRATEGIES, 2):
            for subset in SUBSETS:
                key = side, size, first, second, subset
                values = differences(data, *key)
                stats = estimate(values)
                if subset != "gap_free":
                    old = previous[key]
                    if int(old["pairs"]) != len(values):
                        raise ValueError(f"Pair count mismatch {key}")
                    for before, after in (("mean_difference_usd", "mean_usd"),
                                          ("ci95_low", "t_low"), ("ci95_high", "t_high")):
                        value = stats[after]
                        if (old[before] == "") != (value is None) or (
                                value is not None and not math.isclose(
                                    float(old[before]), value, rel_tol=1e-11, abs_tol=1e-9)):
                            raise ValueError(f"Mismatch {key} {before}")
                p = None
                if subset == "all" and values.std(ddof=1) > 0:
                    statistic = abs(values.mean()) * math.sqrt(len(values)) / values.std(ddof=1)
                    p = float(2 * t.sf(statistic, len(values) - 1))
                rows.append(dict(side=side, shares=size, first=first, second=second,
                                 subset=subset, **stats, p_two_sided=p, p_holm=None))
    primary = [row for row in rows if row["subset"] == "all"]
    adjusted = holm([1 if r["p_two_sided"] is None else r["p_two_sided"] for r in primary])
    for row, p in zip(primary, adjusted):
        if row["p_two_sided"] is not None:
            row["p_holm"] = p
    with output.open("x", newline="", encoding="utf-8") as stream:
        writer = csv.DictWriter(stream, fieldnames=list(rows[0]), lineterminator="\n")
        writer.writeheader()
        writer.writerows(rows)
    print("Reconciled 108 earlier comparisons and wrote 162 rows")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    parser.add_argument("output", type=Path)
    run(**vars(parser.parse_args()))
