"""Reconcile sensitivity exports with the existing strategy summary."""
import csv
import math
from collections import Counter

from analyze_shortfall_sensitivity import AXES, base


def read(name):
    with (base.DEFAULT_OUTPUT_DIRECTORY / name).open(newline="", encoding="utf-8") as f:
        return list(csv.DictReader(f))


def key(row, prefix=""):
    return (row["study"], row["strategy"], *(float(row[prefix+k]) for k in AXES))


def check(x, y):
    if not math.isclose(float(x), float(y), abs_tol=1e-9):
        raise ValueError((x, y))


def main():
    data = {key(r): r for r in read("strategy_summary.csv")}
    ranks = read("common_rankings.csv")
    if len(data) != 180 or len(ranks) != 180 or set(map(key, ranks)) != set(data):
        raise ValueError("Ranking coverage mismatch")
    for row in ranks:
        old = data[key(row)]
        for field in ("mean_fill_rate", "completion_probability"):
            check(row[field], old[field])
        if int(row["common_count"]) == int(old["available_shortfall_count"]) > 0:
            check(row["common_shortfall_bps"], old["shortfall_bps_mean"])
    seen = set()
    totals = Counter()
    for row in read("sensitivity_summary.csv"):
        a, b = key(row, "low_"), key(row, "high_")
        if (a, b) in seen:
            raise ValueError("Duplicate contrast")
        seen.add((a, b))
        totals[row["axis"]] += 1
        corners = [(b, 1), (a, -1)]
        if row["axis"] == "duration_by_rate":
            corners = [(a, 1), (b, 1), (a[:4]+b[4:], -1), (b[:4]+a[4:], -1)]
        for old, new in (("mean_fill_rate", "fill_change_pp"),
                         ("completion_probability", "completion_change_pp"),
                         ("shortfall_bps_mean", "shortfall_change_bps_mean")):
            if old == "shortfall_bps_mean" and row["matched"] != row["seeds"]:
                continue
            scale = 1 if old == "shortfall_bps_mean" else 100
            check(row[new], scale * sum(w*float(data[k][old]) for k, w in corners))
    expected = dict(parent_quantity=24, participation_bps=69, execution_seconds=60,
                    arrival_rate=60, duration_by_rate=48)
    if totals != expected:
        raise ValueError(totals)
    print("Verified coverage and comparable means", totals)


if __name__ == "__main__":
    main()
