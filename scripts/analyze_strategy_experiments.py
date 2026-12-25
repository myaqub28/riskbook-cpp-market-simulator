"""Analyze matched RiskBook baseline execution experiments."""

import csv
import statistics
import sys

from collections import defaultdict
from itertools import combinations
from pathlib import Path

import numpy as np

from validate_strategy_experiments import (
    read_dataset,
    validate_dataset,
)


STRATEGIES = ("Immediate", "TWAP", "POV")

BOOTSTRAP_SAMPLES = 10000
BOOTSTRAP_SEED = 42

T_CRITICAL_99_DF = 1.9842169515086827
TIE_TOLERANCE = 1e-8


def write_csv(path, rows):
    if not rows:
        raise ValueError(f"No rows available for {path}")

    with path.open(
        "w",
        encoding="utf-8",
        newline="",
    ) as file:
        writer = csv.DictWriter(
            file,
            fieldnames=list(rows[0]),
            lineterminator="\n",
        )

        writer.writeheader()
        writer.writerows(rows)


def group_results(rows):
    groups = defaultdict(dict)

    for row in rows:
        seed = int(row["seed"])
        strategy = row["strategy"]

        groups[seed][strategy] = row

    return dict(sorted(groups.items()))


def describe(values):
    if len(values) < 2:
        raise ValueError(
            "At least two observations are required"
        )

    return {
        "mean": statistics.mean(values),
        "median": statistics.median(values),
        "std_dev": statistics.stdev(values),
        "minimum": min(values),
        "maximum": max(values),
        "p05": float(np.percentile(values, 5)),
        "p25": float(np.percentile(values, 25)),
        "p75": float(np.percentile(values, 75)),
        "p95": float(np.percentile(values, 95)),
    }


def student_interval(values):
    count = len(values)

    if count != 100:
        raise ValueError(
            "Baseline Student interval requires 100 pairs"
        )

    mean = statistics.mean(values)
    std_dev = statistics.stdev(values)

    standard_error = std_dev / count**0.5

    margin = T_CRITICAL_99_DF * standard_error

    return mean - margin, mean + margin


def bootstrap_interval(values):
    generator = np.random.default_rng(
        BOOTSTRAP_SEED
    )

    observations = np.asarray(
        values,
        dtype=np.float64,
    )

    samples = generator.choice(
        observations,
        size=(BOOTSTRAP_SAMPLES, len(observations)),
        replace=True,
    )

    means = samples.mean(axis=1)

    lower, upper = np.percentile(
        means,
        [2.5, 97.5],
    )

    return float(lower), float(upper)


def strategy_summary(groups, strategy):
    rows = [
        group[strategy]
        for group in groups.values()
    ]

    completed = [
        row
        for row in rows
        if row["fully_executed"] == "1"
    ]

    costs = [
        float(row["execution_cost_dollars"])
        for row in completed
    ]

    costs_bps = [
        float(row["execution_cost_bps"])
        for row in completed
    ]

    participation = [
        float(row["realized_participation_rate"])
        for row in rows
        if row["realized_participation_rate"] != ""
    ]

    fill_rates = [
        float(row["fill_rate"])
        for row in rows
    ]

    child_orders = [
        int(row["child_order_count"])
        for row in rows
    ]

    trades = [
        int(row["trade_count"])
        for row in rows
    ]

    external_volume = [
        int(row["external_traded_volume"])
        for row in rows
    ]

    result = {
        "strategy": strategy,
        "observations": len(rows),
        "completed_orders": len(completed),
        "completion_rate": len(completed) / len(rows),
        "mean_fill_rate": statistics.mean(fill_rates),
        "mean_child_orders": statistics.mean(child_orders),
        "mean_trade_count": statistics.mean(trades),
        "mean_external_volume": statistics.mean(
            external_volume
        ),
        "mean_participation": statistics.mean(
            participation
        ),
        "std_participation": statistics.stdev(
            participation
        ),
    }

    for name, value in describe(costs).items():
        result[f"cost_dollars_{name}"] = value

    for name, value in describe(costs_bps).items():
        result[f"cost_bps_{name}"] = value

    return result


def paired_observations(groups, first, second):
    pairs = []

    for seed, group in groups.items():
        baseline = group[first]
        alternative = group[second]

        if baseline["fully_executed"] != "1":
            continue

        if alternative["fully_executed"] != "1":
            continue

        if not baseline["execution_cost_dollars"]:
            continue

        if not alternative["execution_cost_dollars"]:
            continue

        first_cost = float(
            baseline["execution_cost_dollars"]
        )

        second_cost = float(
            alternative["execution_cost_dollars"]
        )

        first_bps = float(
            baseline["execution_cost_bps"]
        )

        second_bps = float(
            alternative["execution_cost_bps"]
        )

        savings = first_cost - second_cost

        if savings > TIE_TOLERANCE:
            winner = second
        elif savings < -TIE_TOLERANCE:
            winner = first
        else:
            winner = "Tie"

        pairs.append({
            "seed": seed,
            "baseline": first,
            "alternative": second,
            "baseline_cost_dollars": first_cost,
            "alternative_cost_dollars": second_cost,
            "savings_dollars": savings,
            "savings_bps": first_bps - second_bps,
            "winner": winner,
        })

    return pairs


def pairwise_summary(pairs):
    if len(pairs) != 100:
        raise ValueError(
            "Expected 100 comparable baseline pairs"
        )

    first = pairs[0]["baseline"]
    second = pairs[0]["alternative"]

    first_costs = [
        row["baseline_cost_dollars"]
        for row in pairs
    ]

    second_costs = [
        row["alternative_cost_dollars"]
        for row in pairs
    ]

    savings = [
        row["savings_dollars"]
        for row in pairs
    ]

    savings_bps = [
        row["savings_bps"]
        for row in pairs
    ]

    wins = sum(
        row["winner"] == second
        for row in pairs
    )

    losses = sum(
        row["winner"] == first
        for row in pairs
    )

    ties = len(pairs) - wins - losses

    t_lower, t_upper = student_interval(savings)

    bootstrap_lower, bootstrap_upper = (
        bootstrap_interval(savings)
    )

    t_bps_lower, t_bps_upper = student_interval(
        savings_bps
    )

    bootstrap_bps_lower, bootstrap_bps_upper = (
        bootstrap_interval(savings_bps)
    )

    baseline_mean = statistics.mean(first_costs)
    mean_savings = statistics.mean(savings)

    relative_reduction = (
        mean_savings / baseline_mean
        if baseline_mean > 0
        else None
    )

    result = {
        "baseline": first,
        "alternative": second,
        "comparable_pairs": len(pairs),
        "alternative_wins": wins,
        "baseline_wins": losses,
        "ties": ties,
        "alternative_win_rate": wins / len(pairs),
        "baseline_mean_cost": baseline_mean,
        "alternative_mean_cost": statistics.mean(
            second_costs
        ),
        "relative_cost_reduction": relative_reduction,
        "pearson_correlation": statistics.correlation(
            first_costs,
            second_costs,
        ),
        "student_95_lower": t_lower,
        "student_95_upper": t_upper,
        "bootstrap_95_lower": bootstrap_lower,
        "bootstrap_95_upper": bootstrap_upper,
        "student_bps_95_lower": t_bps_lower,
        "student_bps_95_upper": t_bps_upper,
        "bootstrap_bps_95_lower": bootstrap_bps_lower,
        "bootstrap_bps_95_upper": bootstrap_bps_upper,
        "bootstrap_samples": BOOTSTRAP_SAMPLES,
        "bootstrap_seed": BOOTSTRAP_SEED,
    }

    for name, value in describe(savings).items():
        result[f"savings_dollars_{name}"] = value

    for name, value in describe(savings_bps).items():
        result[f"savings_bps_{name}"] = value

    return result


def print_strategy_summary(summary):
    print(f"\n=== {summary['strategy']} ===")

    print(
        f"Mean cost: "
        f"${summary['cost_dollars_mean']:.4f}"
    )

    print(
        f"Median cost: "
        f"${summary['cost_dollars_median']:.4f}"
    )

    print(
        f"Standard deviation: "
        f"${summary['cost_dollars_std_dev']:.4f}"
    )

    print(
        f"Mean cost (bps): "
        f"{summary['cost_bps_mean']:.6f}"
    )

    print(
        f"Completion rate: "
        f"{summary['completion_rate']:.2%}"
    )

    print(
        f"Mean participation: "
        f"{summary['mean_participation']:.4%}"
    )

    print(
        f"Mean child orders: "
        f"{summary['mean_child_orders']:.2f}"
    )


def print_pairwise_summary(summary):
    first = summary["baseline"]
    second = summary["alternative"]

    print(f"\n=== {first} vs {second} ===")

    print(
        f"Comparable pairs: "
        f"{summary['comparable_pairs']}"
    )

    print(
        f"Mean savings: "
        f"${summary['savings_dollars_mean']:.4f}"
    )

    print(
        f"Mean savings (bps): "
        f"{summary['savings_bps_mean']:.6f}"
    )

    print(
        f"Student 95% CI: "
        f"[${summary['student_95_lower']:.4f}, "
        f"${summary['student_95_upper']:.4f}]"
    )

    print(
        f"Bootstrap 95% CI: "
        f"[${summary['bootstrap_95_lower']:.4f}, "
        f"${summary['bootstrap_95_upper']:.4f}]"
    )

    print(
        f"{second} win rate: "
        f"{summary['alternative_win_rate']:.2%}"
    )

    print(
        f"Pearson correlation: "
        f"{summary['pearson_correlation']:.6f}"
    )


def main():
    if len(sys.argv) != 3:
        print(
            "Usage: python3 analyze_strategy_experiments.py "
            "<input.csv> <output_directory>",
            file=sys.stderr,
        )
        return 1

    input_path = Path(sys.argv[1])
    output_directory = Path(sys.argv[2])

    try:
        rows = read_dataset(input_path)
        validate_dataset(rows)

        groups = group_results(rows)

        output_directory.mkdir(
            parents=True,
            exist_ok=True,
        )

        summaries = []
        comparisons = []
        all_savings = []

        print("RiskBook | Strategy Statistical Analysis")

        for strategy in STRATEGIES:
            summary = strategy_summary(
                groups,
                strategy,
            )

            summaries.append(summary)
            print_strategy_summary(summary)

        for first, second in combinations(STRATEGIES, 2):
            pairs = paired_observations(
                groups,
                first,
                second,
            )

            comparison = pairwise_summary(pairs)

            comparisons.append(comparison)
            all_savings.extend(pairs)

            print_pairwise_summary(comparison)

        write_csv(
            output_directory / "strategy_summary.csv",
            summaries,
        )

        write_csv(
            output_directory / "strategy_pairwise.csv",
            comparisons,
        )

        write_csv(
            output_directory / "strategy_savings.csv",
            all_savings,
        )

        print("\nStatistical analysis completed.")
        print(f"Output directory: {output_directory}")

        return 0

    except (OSError, ValueError, csv.Error) as error:
        print(
            f"Analysis failed: {error}",
            file=sys.stderr,
        )
        return 1


if __name__ == "__main__":
    raise SystemExit(main())