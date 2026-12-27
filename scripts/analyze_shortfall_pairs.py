"""Matched shortfall differences in basis points. Positive favors the second strategy."""
import argparse
import csv
import math
from itertools import combinations
from pathlib import Path

import numpy as np

import analyze_strategy_shortfall as base

PAIRS = tuple(combinations(("Immediate", "TWAP", "POV"), 2))
EPS = 1e-10
REPETITIONS = 10_000
SEED = 42


def bootstrap(values):
    """Percentile interval for the mean, resampling whole paired differences."""
    if len(values) < 2:
        return None, None
    rng = np.random.default_rng(SEED)
    means = rng.choice(values, size=(REPETITIONS, len(values))).mean(axis=1)
    return tuple(map(float, np.percentile(means, [2.5, 97.5])))


def summarize(experiments, first, second):
    execution, opportunity, shortfall, completed = [], [], [], []
    left_missing = right_missing = both_missing = joint = 0
    for seed in sorted(experiments):
        left, right = (experiments[seed][s] for s in (first, second))
        full = all(int(row["unfilled_quantity"]) == 0 for row in (left, right))
        joint += full
        x, y = map(base.financial_components, (left, right))
        if x is None or y is None:
            left_missing += x is None
            right_missing += y is None
            both_missing += x is None and y is None
            continue
        e, o, delta = (a - b for a, b in zip(x, y))
        if not math.isclose(delta, e + o, rel_tol=1e-10, abs_tol=2e-8):
            raise ValueError(f"Paired decomposition failed at seed {seed}")
        execution.append(e)
        opportunity.append(o)
        shortfall.append(delta)
        if full:
            completed.append(delta)

    n = len(shortfall)
    missing = left_missing + right_missing - both_missing
    if n + missing != len(experiments):
        raise ValueError("Inconsistent pair counts")
    result = dict(
        first=first, second=second, possible=len(experiments), available=n,
        missing=missing, first_missing=left_missing, second_missing=right_missing,
        both_missing=both_missing, jointly_complete=joint,
        completed_missing=joint - len(completed),
        additional_measurable=n - len(completed),
    )
    for name, values in (
        ("execution_bps", execution), ("opportunity_bps", opportunity),
        ("shortfall_bps", shortfall), ("completed_bps", completed),
    ):
        result.update(base.summarize_distribution(values, name))

    for name, count in (
        ("first_win", sum(d < -EPS for d in shortfall)),
        ("second_win", sum(d > EPS for d in shortfall)),
        ("tie", sum(abs(d) <= EPS for d in shortfall)),
    ):
        low, high = base.wilson_interval(count, n) if n else (None, None)
        result[name + "_count"] = count
        result[name + "_probability"] = count / n if n else None
        result[name + "_wilson_95_lower"] = low
        result[name + "_wilson_95_upper"] = high

    low, high = bootstrap(shortfall)
    result.update(bootstrap_seed=SEED, bootstrap_samples=REPETITIONS,
                  shortfall_bps_bootstrap_95_lower=low,
                  shortfall_bps_bootstrap_95_upper=high)
    a, b = result["shortfall_bps_mean"], result["completed_bps_mean"]
    result["ranking_reversal"] = (
        None if b is None else int((a > EPS and b < -EPS) or (b > EPS and a < -EPS))
    )
    return result


def analyze(directory, reference_directory):
    rows = []
    for filename in base.EXPECTED_ROWS:
        path = directory / filename
        base.validate_dataset(path, reference_directory / filename)
        groups = base.group_observations(base.read_dataset(path, base.EXPECTED_COLUMNS))
        if set(groups) != base.expected_configurations(filename):
            raise ValueError(f"Unexpected configuration coverage in {filename}")
        for config, experiments in sorted(groups.items()):
            meta = base.configuration_metadata(base.STUDY_NAMES[filename], config)
            for pair in PAIRS:
                rows.append({**meta, **summarize(experiments, *pair)})
    return rows


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--directory", type=Path, default=base.DEFAULT_DIRECTORY)
    parser.add_argument("--reference-directory", type=Path, default=base.DEFAULT_REFERENCE_DIRECTORY)
    parser.add_argument("--output-directory", type=Path, default=base.DEFAULT_OUTPUT_DIRECTORY)
    args = parser.parse_args()
    rows = analyze(args.directory, args.reference_directory)
    args.output_directory.mkdir(parents=True, exist_ok=True)
    path = args.output_directory / "pair_summary.csv"
    with path.open("w", encoding="utf-8", newline="") as stream:
        writer = csv.DictWriter(stream, fieldnames=list(rows[0]))
        writer.writeheader()
        writer.writerows(rows)
    print(path, len(rows), "summaries")
    for key in ("possible", "available", "missing", "jointly_complete",
                "additional_measurable", "tie_count", "ranking_reversal"):
        print(key, sum(row[key] or 0 for row in rows))


if __name__ == "__main__":
    main()
