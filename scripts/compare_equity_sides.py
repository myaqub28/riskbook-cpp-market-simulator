"""Compare buy minus sell within each size, strategy and matched simulation seed."""

import argparse
import csv
import statistics
from pathlib import Path

from scipy.stats import t

import analyze_equity as analysis
import validate_equity as validation
from run_equity_sizes import SIZES, STRATEGIES

PRIMARY = "max_drawdown_usd"
BINARY = {"completion_pct", "open_at_last_mark_pct"}


def holm(probabilities):
    """Step-down adjustment, returned in the original order."""
    adjusted = [1.0] * len(probabilities)
    prior = 0.0
    for rank, index in enumerate(sorted(range(len(probabilities)), key=probabilities.__getitem__)):
        p = probabilities[index]
        if not 0 <= p <= 1:
            raise ValueError("Invalid probability")
        prior = min(1.0, max(prior, (len(probabilities) - rank) * p))
        adjusted[index] = prior
    return adjusted


def compare(buy, sell, metric):
    differences = analysis.matched(buy, sell)
    keys = [k for k in sorted(buy) if buy[k] is not None and sell[k] is not None]
    n = len(keys)
    mean, low, high = analysis.estimate(differences)
    if metric in BINARY:
        low = high = None
    p = None
    if metric == PRIMARY and n > 1:
        sd = statistics.stdev(differences)
        if sd > 0:
            p = float(2 * t.sf(abs(mean) * n**0.5 / sd, n - 1))
    return dict(metric=metric, pairs=n,
                buy_mean=statistics.mean(buy[k] for k in keys) if n else None,
                sell_mean=statistics.mean(sell[k] for k in keys) if n else None,
                buy_minus_sell=mean, ci95_low=low, ci95_high=high,
                p_two_sided=p, p_holm=None)


def load(root, side, shares, seeds):
    directory = root / str(shares)
    validation.validate(directory, seeds, 120, side, shares)
    result = {strategy: {} for strategy in STRATEGIES}
    for row in validation.read(directory / "risk.csv", validation.RISK):
        result[row["strategy"]][int(row["seed"])] = analysis.metrics(row)
    return result


def run(buy, sell, output, seeds):
    if output.exists():
        raise FileExistsError(output)
    rows = []
    for shares in SIZES:
        left = load(buy, "buy", shares, seeds)
        right = load(sell, "sell", shares, seeds)
        for strategy in STRATEGIES:
            for metric in left[strategy][1]:
                a = {k: v[metric] for k, v in left[strategy].items()}
                b = {k: v[metric] for k, v in right[strategy].items()}
                rows.append(dict(shares=shares, strategy=strategy, **compare(a, b, metric)))
    primary = [row for row in rows if row["metric"] == PRIMARY]
    # Retain untestable cells in the family size, leaving their p-values blank.
    adjusted = holm([1.0 if r["p_two_sided"] is None else r["p_two_sided"] for r in primary])
    for row, p in zip(primary, adjusted):
        if row["p_two_sided"] is not None:
            row["p_holm"] = p
    with output.open("x", encoding="utf-8", newline="") as stream:
        writer = csv.DictWriter(stream, fieldnames=list(rows[0]), lineterminator="\n")
        writer.writeheader()
        writer.writerows(rows)
    print(f"{len(rows)} comparisons across {len(primary)} drawdown contrasts")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("buy", "sell", "output"):
        parser.add_argument(name, type=Path)
    parser.add_argument("--seeds", type=int, default=100)
    run(**vars(parser.parse_args()))
