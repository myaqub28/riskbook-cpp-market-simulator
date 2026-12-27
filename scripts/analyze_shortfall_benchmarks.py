"""Residual valuation diagnostics. All scenarios use the same complete seed triplets."""
import argparse
import csv
from collections import Counter
from pathlib import Path
from statistics import fmean, median

import analyze_strategy_shortfall as base

NAMES = ("Immediate", "TWAP", "POV")
SCENARIOS = ("reported", "shared_median", "zero_drift", "residual_plus_5bp")


def values(row, mark):
    """The 5 bp stress adds 5 bp times the unfilled fraction to reported shortfall."""
    side = {"Buy": 1, "Sell": -1}[row["side"]]
    residual = int(row["unfilled_quantity"]) / int(row["parent_quantity"])
    execution, _, total = base.financial_components(row)
    shared = execution + side * residual * (mark / float(row["arrival_midpoint"]) - 1) * 10000
    return total, shared, execution, total + 5 * residual


def summarize(experiments):
    stats = {s: Counter() for s in NAMES}
    scores = {s: [] for s in NAMES}
    fills = {s: [] for s in NAMES}
    differing = 0
    for seed, rows in sorted(experiments.items()):
        if set(rows) != set(NAMES):
            raise ValueError(f"Incomplete strategy triplet at seed {seed}")
        if len({(r["side"], float(r["arrival_midpoint"]), int(r["parent_quantity"]))
                for r in rows.values()}) != 1:
            raise ValueError(f"Unmatched inputs at seed {seed}")
        marks = []
        for s in NAMES:
            row = rows[s]
            if row["terminal_midpoint"]:
                marks.append(float(row["terminal_midpoint"]))
            if int(row["unfilled_quantity"]):
                cost = base.optional_float(row, "opportunity_cost_bps")
                label = ("missing" if cost is None else "zero" if abs(cost) <= 1e-10
                         else "negative" if cost < 0 else "positive")
                stats[s][label] += 1
        if len(marks) != 3 or any(not r["implementation_shortfall_bps"] for r in rows.values()):
            continue
        differing += max(marks) - min(marks) > 1e-10
        for s in NAMES:
            scores[s].append(values(rows[s], median(marks)))
            fills[s].append(int(rows[s]["executed_quantity"]) / int(rows[s]["parent_quantity"]))
    n = len(scores[NAMES[0]])
    means = {s: [fmean(col) for col in zip(*scores[s])] for s in NAMES}
    for s in NAMES:
        result = dict(strategy=s, seeds=len(experiments), common_count=n,
                      excluded=len(experiments)-n, different_marks=differing,
                      incomplete=sum(stats[s].values()),
                      common_fill=fmean(fills[s]) if n else None)
        for label in ("negative", "zero", "positive", "missing"):
            result["opportunity_"+label] = stats[s][label]
        for i, scenario in enumerate(SCENARIOS):
            result[scenario+"_bps"] = means[s][i] if n else None
            result[scenario+"_rank"] = (1 + sum(means[t][i] < means[s][i]-1e-10
                                                for t in NAMES)) if n else None
        yield result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--directory", type=Path, default=base.DEFAULT_DIRECTORY)
    parser.add_argument("--reference-directory", type=Path, default=base.DEFAULT_REFERENCE_DIRECTORY)
    parser.add_argument("--output-directory", type=Path, default=base.DEFAULT_OUTPUT_DIRECTORY)
    args = parser.parse_args()
    output = []
    for filename, study in base.STUDY_NAMES.items():
        path = args.directory / filename
        base.validate_dataset(path, args.reference_directory / filename)
        groups = base.group_observations(base.read_dataset(path, base.EXPECTED_COLUMNS))
        if set(groups) != base.expected_configurations(filename):
            raise ValueError(filename)
        for cfg, experiments in sorted(groups.items()):
            meta = base.configuration_metadata(study, cfg)
            output.extend({**meta, **r} for r in summarize(experiments))
    args.output_directory.mkdir(parents=True, exist_ok=True)
    path = args.output_directory / "benchmark_summary.csv"
    with path.open("w", newline="", encoding="utf-8") as stream:
        writer = csv.DictWriter(stream, fieldnames=list(output[0]))
        writer.writeheader()
        writer.writerows(output)
    print(path, len(output), "rows")
    for name in SCENARIOS:
        print(name, Counter(r["strategy"] for r in output if r[name+"_rank"] == 1))


if __name__ == "__main__":
    main()
