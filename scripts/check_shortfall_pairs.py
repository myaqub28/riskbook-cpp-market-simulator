"""Independently reconcile default pair_summary.csv with raw matched rows."""
import csv
import math
import statistics
from collections import defaultdict
from itertools import combinations

import analyze_strategy_shortfall as base


def key(row):
    return (int(row["parent_quantity"]), float(row["execution_seconds"]),
            float(row["arrival_rate"]), int(row["participation_bps"]))


def check(row, field, expected):
    actual = row[field]
    if expected is None:
        ok = actual == ""
    else:
        ok = actual != "" and math.isclose(float(actual), expected, abs_tol=1e-9)
    if not ok:
        raise ValueError((row["study"], key(row), field, actual, expected))


def main():
    summaries = {}
    path = base.DEFAULT_OUTPUT_DIRECTORY / "pair_summary.csv"
    with path.open(newline="") as stream:
        for row in csv.DictReader(stream):
            index = row["study"], key(row), row["first"], row["second"]
            if index in summaries:
                raise ValueError(f"Duplicate summary {index}")
            summaries[index] = row
    count = 0
    for filename, study in base.STUDY_NAMES.items():
        groups = defaultdict(dict)
        with (base.DEFAULT_DIRECTORY / filename).open(newline="") as stream:
            for raw in csv.DictReader(stream):
                group = groups[key(raw)]
                index = int(raw["seed"]), raw["strategy"]
                if index in group:
                    raise ValueError(f"Duplicate input {index}")
                group[index] = raw
        if set(groups) != base.expected_configurations(filename):
            raise ValueError(study)
        for config, data in groups.items():
            for a, b in combinations(("Immediate", "TWAP", "POV"), 2):
                row = summaries.pop((study, config, a, b))
                count += 1
                values, complete, opp = [], [], []
                joint = 0
                for seed in range(1, base.EXPERIMENTS_PER_CONFIGURATION + 1):
                    x, y = data[seed, a], data[seed, b]
                    full = int(x["unfilled_quantity"]) == int(y["unfilled_quantity"]) == 0
                    joint += full
                    field = "implementation_shortfall_bps"
                    if "" in (x[field], y[field]):
                        continue
                    values.append(float(x[field]) - float(y[field]))
                    opp.append(float(x["opportunity_cost_bps"]) - float(y["opportunity_cost_bps"]))
                    if full:
                        complete.append(values[-1])
                check(row, "available", len(values))
                check(row, "missing", base.EXPERIMENTS_PER_CONFIGURATION - len(values))
                check(row, "jointly_complete", joint)
                check(row, "additional_measurable", len(values) - len(complete))
                check(row, "first_win_count", sum(v < -1e-10 for v in values))
                check(row, "second_win_count", sum(v > 1e-10 for v in values))
                check(row, "tie_count", sum(abs(v) <= 1e-10 for v in values))
                for name, series in (("shortfall", values), ("completed", complete),
                                     ("opportunity", opp),
                                     ("execution", [v-o for v, o in zip(values, opp)])):
                    check(row, name + "_bps_mean", statistics.mean(series) if series else None)
    if summaries:
        raise ValueError("Unexpected extra summaries")
    print(f"Reconciled counts and means for {count} matched summaries")


if __name__ == "__main__":
    main()
