"""Adjacent setting changes and local duration-by-rate interactions on matched seeds."""
import argparse
import csv
import math
from itertools import product
from pathlib import Path
from statistics import fmean

import analyze_strategy_shortfall as base

AXES = ("parent_quantity", "execution_seconds", "arrival_rate", "participation_bps")
STRATEGIES = ("Immediate", "TWAP", "POV")


def contrasts(groups):
    """Corners are low, high duration, high rate, both high for interactions."""
    levels = [sorted(set(axis)) for axis in zip(*groups)]
    if set(product(*levels)) != set(groups):
        raise ValueError("Incomplete factorial grid")
    for low in sorted(groups):
        neighbors = {}
        for i, values in enumerate(levels):
            if low[i] == values[-1]:
                continue
            high = list(low)
            high[i] = values[values.index(low[i]) + 1]
            neighbors[i] = tuple(high)
            yield AXES[i], (low, tuple(high)), (-1, 1)
        if 1 in neighbors and 2 in neighbors:
            d, r = neighbors[1], neighbors[2]
            both = (low[0], d[1], r[2], low[3])
            yield "duration_by_rate", (low, d, r, both), (1, -1, -1, 1)


def comparison(samples, weights):
    """Use all seeds for completion and fill. Financial changes require every corner."""
    if len(samples) != len(weights) or any(set(s) != set(samples[0]) for s in samples):
        raise ValueError("Unmatched seeds or weights")
    complete, fill, deltas = [], [], []
    for seed in sorted(samples[0]):
        entries = [sample[seed] for sample in samples]
        complete.append(sum(w * e[0] for w, e in zip(weights, entries)))
        fill.append(math.fsum(w * e[1] for w, e in zip(weights, entries)))
        if any(e[2] is None for e in entries):
            continue
        values = tuple(math.fsum(w * e[2][i] for w, e in zip(weights, entries))
                       for i in range(3))
        if not math.isclose(values[0]+values[1], values[2], abs_tol=5e-8):
            raise ValueError("Contrast decomposition failed")
        deltas.append(values)
    result = dict(seeds=len(complete), matched=len(deltas), excluded=len(complete)-len(deltas),
                  completion_change_pp=100*fmean(complete), fill_change_pp=100*fmean(fill))
    for i, name in enumerate(("execution", "opportunity", "shortfall")):
        result.update(base.summarize_distribution([v[i] for v in deltas], name+"_change_bps"))
    return result


def prepare(experiments):
    samples = {s: {} for s in STRATEGIES}
    for seed, observations in experiments.items():
        for s in STRATEGIES:
            r = observations[s]
            samples[s][seed] = (int(r["unfilled_quantity"]) == 0,
                                int(r["executed_quantity"])/int(r["parent_quantity"]),
                                base.financial_components(r))
    return samples


def rankings(samples):
    common = [seed for seed in sorted(samples[STRATEGIES[0]])
              if all(samples[s][seed][2] is not None for s in STRATEGIES)]
    means = {s: fmean(samples[s][k][2][2] for k in common) for s in STRATEGIES} if common else {}
    for s in STRATEGIES:
        entries = samples[s]
        yield dict(strategy=s, seeds=len(entries), common_count=len(common),
                   excluded=len(entries)-len(common),
                   completion_probability=fmean(e[0] for e in entries.values()),
                   mean_fill_rate=fmean(e[1] for e in entries.values()),
                   common_shortfall_bps=means.get(s),
                   rank=1+sum(v < means[s]-1e-10 for v in means.values()) if common else None)


def analyze(directory, reference):
    ranks, changes = [], []
    for filename, study in base.STUDY_NAMES.items():
        path = directory / filename
        base.validate_dataset(path, reference / filename)
        groups = base.group_observations(base.read_dataset(path, base.EXPECTED_COLUMNS))
        if set(groups) != base.expected_configurations(filename):
            raise ValueError(filename)
        samples = {cfg: prepare(exps) for cfg, exps in groups.items()}
        for cfg in sorted(groups):
            meta = base.configuration_metadata(study, cfg)
            ranks.extend({**meta, **row} for row in rankings(samples[cfg]))
        for axis, corners, weights in contrasts(groups):
            meta = dict(study=study, axis=axis)
            for prefix, cfg in (("low", corners[0]), ("high", corners[-1])):
                meta.update({prefix+"_"+name: v for name, v in zip(AXES, cfg)})
            for s in STRATEGIES:
                result = comparison([samples[c][s] for c in corners], weights)
                changes.append({**meta, "strategy": s, **result})
    return ranks, changes


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--directory", type=Path, default=base.DEFAULT_DIRECTORY)
    parser.add_argument("--reference-directory", type=Path, default=base.DEFAULT_REFERENCE_DIRECTORY)
    parser.add_argument("--output-directory", type=Path, default=base.DEFAULT_OUTPUT_DIRECTORY)
    args = parser.parse_args()
    ranks, changes = analyze(args.directory, args.reference_directory)
    args.output_directory.mkdir(parents=True, exist_ok=True)
    for filename, rows in (("common_rankings.csv", ranks), ("sensitivity_summary.csv", changes)):
        path = args.output_directory / filename
        with path.open("w", newline="", encoding="utf-8") as stream:
            writer = csv.DictWriter(stream, fieldnames=list(rows[0]))
            writer.writeheader()
            writer.writerows(rows)
        print(path, len(rows), "rows")


if __name__ == "__main__":
    main()
