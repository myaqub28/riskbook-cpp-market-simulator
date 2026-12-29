"""Compare sampled maximum drawdown with a quarter-second reference grid."""

import argparse
import csv
import statistics
import subprocess
from pathlib import Path

import analyze_equity as analysis
import validate_equity as validation

GRIDS = (480, 240, 120, 60, 24, 12)


def aligned(fine, coarse, intervals):
    if intervals <= 0 or 480 % intervals:
        raise ValueError("Expected a subset of the reference grid")
    stride = 480 // intervals
    # Index zero is the pre-warmup account. Index one starts the execution grid.
    selected = (row for row in fine if int(row["sample_index"]) == 0
                or (int(row["sample_index"]) - 1) % stride == 0)
    for a, b in zip(selected, coarse, strict=True):
        for key in ("seed", "strategy", *validation.BALANCES):
            if a[key] != b[key]:
                raise ValueError(f"Shared sample mismatch: {key}, seed {b['seed']}")
        if abs(float(a["time_seconds"]) - float(b["time_seconds"])) > 1e-12:
            raise ValueError("Shared timestamps differ")


def compare(reference, sampled):
    if reference.keys() != sampled.keys() or not reference:
        raise ValueError("Expected matching, nonempty seed sets")
    gaps = [float((reference[k] - sampled[k]) / 100) for k in sorted(reference)]
    if min(gaps) < 0:
        raise ValueError("Coarser subset exceeded reference drawdown")
    mean, low, high = analysis.estimate(gaps)
    return dict(pairs=len(gaps), mean_drawdown_usd=float(statistics.mean(sampled.values()) / 100),
                mean_gap_usd=mean, ci95_low=low, ci95_high=high,
                smaller_count=sum(x > 0 for x in gaps), largest_gap_usd=max(gaps))


def summarize(root, seeds):
    results = []
    for intervals in GRIDS:
        folder = root / str(intervals)
        validation.validate(folder, seeds, intervals, "buy", 10000)
        if intervals != 480:
            with (root / "480/equity.csv").open(newline="") as fine, (
                    folder / "equity.csv").open(newline="") as coarse:
                aligned(csv.DictReader(fine), csv.DictReader(coarse), intervals)
        data = {name: {} for name in validation.STRATEGIES}
        for row in validation.read(folder / "risk.csv", validation.RISK):
            data[row["strategy"]][row["seed"]] = row["max_drawdown_cents"]
        if intervals == 480:
            reference = data
        for name, values in data.items():
            results.append(dict(seconds=120 / intervals, strategy=name,
                                **compare(reference[name], values)))
        print(f"Validated {120 / intervals:g} seconds", flush=True)
    with (root / "sampling.csv").open("x", newline="", encoding="utf-8") as stream:
        writer = csv.DictWriter(stream, fieldnames=list(results[0]), lineterminator="\n")
        writer.writeheader()
        writer.writerows(results)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("executable", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--seeds", type=int, default=100)
    args = parser.parse_args()
    if args.seeds < 1 or not args.executable.is_file():
        parser.error("Provide a positive seed count and an existing exporter")
    args.output.mkdir(exist_ok=False)
    for grid in GRIDS:
        subprocess.run([args.executable.resolve(), args.output / str(grid), str(args.seeds),
                        str(grid), "buy", "10000"], check=True)
    summarize(args.output, args.seeds)
