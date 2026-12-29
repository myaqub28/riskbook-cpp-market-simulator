"""Inventory exposure for the 120-second, 12-decision order-size experiment."""

import argparse
import csv
import itertools
import statistics
from pathlib import Path

import analyze_equity as analysis
import validate_equity as validation
from run_equity_sizes import SIZES, STRATEGIES


def inventory(rows, shares):
    # Skip the separate pre-warmup sample. Each grid observation is post-trade.
    if len(rows) != 122 or int(rows[0]["position"]) != 0:
        raise ValueError("Expected opening observation and 121 execution samples")
    total = previous = 0
    for i, row in enumerate(rows[1:]):
        quantity = abs(int(row["position"]))
        if float(row["time_seconds"]) != 60 + i or not previous <= quantity <= shares:
            raise ValueError("Unexpected execution grid or inventory")
        if i % 10 and quantity != previous:
            raise ValueError("Position changed outside the expected decision grid")
        if i < 120:
            total += quantity  # One second per interval. Terminal fills add no holding time.
        previous = quantity
    return total


def load(folder, side, shares, seeds):
    validation.validate(folder, seeds, 120, side, shares)
    paths = {name: {} for name in STRATEGIES}
    with (folder / "equity.csv").open(newline="", encoding="utf-8") as stream:
        samples = csv.DictReader(stream)
        for row in validation.read(folder / "risk.csv", validation.RISK):
            total = inventory(list(itertools.islice(samples, 122)), shares)
            name, seed = row["strategy"], int(row["seed"])
            paths[name][seed] = dict(
                side=side, shares=shares, strategy=name, seed=seed,
                executed=int(row["executed"]), complete=int(row["unfilled"] == 0),
                share_seconds=total, avg_inventory=total / 120,
                exposure_pct=100 * total / (120 * shares),
                fill_pct=100 * int(row["executed"]) / shares,
                max_drawdown_usd=float(row["max_drawdown_cents"] / 100),
                missing=int(row["missing"]))
    return paths


def paired(first, second, completed_only):
    if first.keys() != second.keys():
        raise ValueError("Mismatched seeds")
    keys = [k for k in sorted(first)
            if not completed_only or (first[k]["complete"] and second[k]["complete"])]
    diff = [first[k]["max_drawdown_usd"] - second[k]["max_drawdown_usd"] for k in keys]
    mean, low, high = analysis.estimate(diff)
    return dict(pairs=len(keys), mean_difference_usd=mean, ci95_low=low, ci95_high=high)


def write(path, rows):
    with path.open("x", encoding="utf-8", newline="") as stream:
        writer = csv.DictWriter(stream, fieldnames=list(rows[0]), lineterminator="\n")
        writer.writeheader()
        writer.writerows(rows)


def run(buy, sell, output, seeds):
    if output.exists():
        raise FileExistsError(output)
    detail, summary, contrasts = [], [], []
    for side, root in (("buy", buy), ("sell", sell)):
        for shares in SIZES:
            paths = load(root / str(shares), side, shares, seeds)
            for name, group in paths.items():
                detail.extend(group.values())
                means = {key: statistics.mean(row[key] for row in group.values())
                         for key in ("executed", "share_seconds", "avg_inventory",
                                     "exposure_pct", "fill_pct", "max_drawdown_usd")}
                summary.append(dict(side=side, shares=shares, strategy=name, seeds=len(group),
                                    completed=sum(r["complete"] for r in group.values()),
                                    paths_with_gaps=sum(r["missing"] > 0 for r in group.values()),
                                    **means))
            for a, b in itertools.combinations(STRATEGIES, 2):
                for restricted in (False, True):
                    contrasts.append(dict(side=side, shares=shares, first=a, second=b,
                                          subset="jointly_completed" if restricted else "all",
                                          **paired(paths[a], paths[b], restricted)))
            print(f"Validated {side} {shares:,}", flush=True)
    output.mkdir()
    write(output / "paths.csv", detail)
    write(output / "exposure.csv", summary)
    write(output / "paired.csv", contrasts)
    print(f"{len(detail)} paths, {len(summary)} summaries, {len(contrasts)} comparisons")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("buy", "sell", "output"):
        parser.add_argument(name, type=Path)
    parser.add_argument("--seeds", type=int, default=100)
    run(**vars(parser.parse_args()))
