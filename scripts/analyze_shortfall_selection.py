"""Available minus jointly completed mean paired shortfall, in basis points."""
import argparse
import csv
import math
from collections import Counter
from pathlib import Path
from statistics import fmean

import numpy as np

import analyze_strategy_shortfall as base
from analyze_shortfall_pairs import EPS, PAIRS, REPETITIONS, SEED

METRICS = ("execution", "opportunity", "shortfall")


def bootstrap(values, full):
    """Resample available seed pairs together. Condition on a defined contrast."""
    n = len(values)
    k = sum(full)
    if not k:
        return 0, 0, None, None
    if k == n:
        return 0, 0, 0.0, 0.0
    rng = np.random.default_rng(SEED)
    indices = rng.integers(n, size=(REPETITIONS, n))
    draws = np.asarray(values)[indices]
    mask = np.asarray(full, dtype=bool)[indices]
    counts = mask.sum(axis=1)
    valid = counts > 0
    completed = (draws * mask).sum(axis=1)[valid] / counts[valid]
    effects = draws.mean(axis=1)[valid] - completed
    used = len(effects)
    if k < 2 or n - k < 2 or used < 2:
        return used, REPETITIONS - used, None, None
    lo, hi = np.percentile(effects, [2.5, 97.5])
    return used, REPETITIONS - used, float(lo), float(hi)


def summarize(experiments, first, second):
    data, flags = [], []
    joint = 0
    for seed in sorted(experiments):
        rows = [experiments[seed][s] for s in (first, second)]
        full = all(int(r["unfilled_quantity"]) == 0 for r in rows)
        joint += full
        a, b = map(base.financial_components, rows)
        if a is None or b is None:
            continue
        delta = tuple(x - y for x, y in zip(a, b))
        if not math.isclose(sum(delta[:2]), delta[2], abs_tol=2e-8, rel_tol=1e-10):
            raise ValueError(f"Invalid decomposition at seed {seed}")
        data.append(delta)
        flags.append(full)

    n, k = len(data), sum(flags)
    possible = len(experiments)
    status = ("unavailable" if not n else "no_completed" if not k
              else "all_completed" if k == n else "mixed")
    result = dict(first=first, second=second, status=status, possible=possible,
                  available=n, missing=possible-n, jointly_complete=joint,
                  completed_missing=joint-k, completed_available=k,
                  incomplete_available=n-k, coverage=n/possible if possible else None)
    for i, metric in enumerate(METRICS):
        values = [row[i] for row in data]
        done = [v for v, full in zip(values, flags) if full]
        partial = [v for v, full in zip(values, flags) if not full]
        total = fmean(values) if n else None
        complete = fmean(done) if done else None
        incomplete = fmean(partial) if partial else None
        shift = total - complete if k else None
        if k and partial:
            weighted = (n-k)/n * (incomplete-complete)
            if not math.isclose(shift, weighted, abs_tol=1e-10):
                raise ValueError("Weighted mean reconciliation failed")
        for label, value in zip(("available", "completed", "incomplete", "shift"),
                                (total, complete, incomplete, shift)):
            result[f"{label}_{metric}_bps"] = value

    x, y = result["available_shortfall_bps"], result["completed_shortfall_bps"]
    result["ranking_reversal"] = None if not k else int(
        (x > EPS and y < -EPS) or (x < -EPS and y > EPS))
    used, skipped, low, high = bootstrap([row[2] for row in data], flags)
    result.update(bootstrap_seed=SEED, bootstrap_valid=used,
                  bootstrap_no_completed=skipped, shift_p025_bps=low,
                  shift_p975_bps=high)
    return result


def index(row):
    return row["study"], base.configuration_key(row), row["first"], row["second"]


def reconcile(rows, path):
    with path.open(newline="", encoding="utf-8") as stream:
        prior = list(csv.DictReader(stream))
    lookup = {index(r): r for r in prior}
    if len(lookup) != len(prior):
        raise ValueError("Duplicate pair summary")
    fields = {k: k for k in ("possible", "available", "missing", "jointly_complete",
                             "completed_missing", "ranking_reversal")}
    fields.update(completed_available="completed_bps_count",
                  incomplete_available="additional_measurable",
                  completed_shortfall_bps="completed_bps_mean")
    for metric in METRICS:
        fields[f"available_{metric}_bps"] = f"{metric}_bps_mean"
    for r in rows:
        old = lookup.pop(index(r))
        for key, column in fields.items():
            value = old[column]
            if r[key] is None:
                ok = value == ""
            else:
                ok = value != "" and math.isclose(r[key], float(value), abs_tol=1e-10)
            if not ok:
                raise ValueError((index(r), key, r[key], value))
    if lookup:
        raise ValueError("Extra pair summaries")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--directory", type=Path, default=base.DEFAULT_DIRECTORY)
    parser.add_argument("--reference-directory", type=Path, default=base.DEFAULT_REFERENCE_DIRECTORY)
    parser.add_argument("--pair-summary", type=Path,
                        default=base.DEFAULT_OUTPUT_DIRECTORY / "pair_summary.csv")
    parser.add_argument("--output-directory", type=Path, default=base.DEFAULT_OUTPUT_DIRECTORY)
    args = parser.parse_args()
    rows = []
    for filename in base.EXPECTED_ROWS:
        path = args.directory / filename
        base.validate_dataset(path, args.reference_directory / filename)
        groups = base.group_observations(base.read_dataset(path, base.EXPECTED_COLUMNS))
        if set(groups) != base.expected_configurations(filename):
            raise ValueError(filename)
        for config, experiments in sorted(groups.items()):
            meta = base.configuration_metadata(base.STUDY_NAMES[filename], config)
            for pair in PAIRS:
                rows.append({**meta, **summarize(experiments, *pair)})
    reconcile(rows, args.pair_summary)
    args.output_directory.mkdir(parents=True, exist_ok=True)
    path = args.output_directory / "selection_summary.csv"
    with path.open("w", newline="", encoding="utf-8") as stream:
        writer = csv.DictWriter(stream, fieldnames=list(rows[0]))
        writer.writeheader()
        writer.writerows(rows)
    print("Reconciled", len(rows), "summaries", Counter(r["status"] for r in rows))
    print("Reversals", sum(r["ranking_reversal"] or 0 for r in rows))
    print(path)


if __name__ == "__main__":
    main()
