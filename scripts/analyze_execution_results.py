import csv
import math
import random

from pathlib import Path
from statistics import mean, median, quantiles, stdev, variance

from validate_execution_results import (
    EXPECTED_EXPERIMENTS,
    load_results,
    require,
    validate_pair,
)

PROJECT_ROOT = Path(__file__).resolve().parent.parent

OUTPUT_FILE = (
    PROJECT_ROOT
    / "data"
    / "experiments"
    / "execution_statistics.csv"
)

BOOTSTRAP_SAMPLES = 10000
BOOTSTRAP_SEED = 42

T_CRITICAL_95_DF99 = 1.9842169515

def bootstrap_mean_interval(
    values: list[float],
) -> tuple[float, float]:
    generator = random.Random(BOOTSTRAP_SEED)

    sample_size = len(values)

    bootstrap_means = []

    for _ in range(BOOTSTRAP_SAMPLES):
        sample = generator.choices(
            values,
            k=sample_size,
        )

        bootstrap_means.append(
            math.fsum(sample) / sample_size
        )

    boundaries = quantiles(
        bootstrap_means,
        n=1000,
        method="inclusive",
    )

    return boundaries[24], boundaries[974]

def calculate_statistics(
    values: list[float],
) -> dict[str, float]:
    count = len(values)

    require(
        count == 100,
        "This baseline analysis requires 100 observations",
    )

    require(
        all(math.isfinite(value) for value in values),
        "Non-finite observation detected",
    )

    average = mean(values)

    sample_std = stdev(values)

    sample_variance = variance(values)

    standard_error = sample_std / math.sqrt(count)

    margin = T_CRITICAL_95_DF99 * standard_error

    quartiles = quantiles(
        values,
        n=4,
        method="inclusive",
    )

    q1 = quartiles[0]
    q3 = quartiles[2]

    bootstrap_lower, bootstrap_upper = (
        bootstrap_mean_interval(values)
    )

    return {
        "count": count,
        "mean": average,
        "median": median(values),
        "standard_deviation": sample_std,
        "variance": sample_variance,
        "standard_error": standard_error,
        "minimum": min(values),
        "maximum": max(values),
        "q1": q1,
        "q3": q3,
        "interquartile_range": q3 - q1,
        "ci_95_lower": average - margin,
        "ci_95_upper": average + margin,
        "bootstrap_95_lower": bootstrap_lower,
        "bootstrap_95_upper": bootstrap_upper,
    }

def print_statistics(
    name: str,
    statistics: dict[str, float],
) -> None:
    print()
    print(f"=== {name} ===")

    for key, value in statistics.items():
        label = key.replace("_", " ").title()

        if key == "count":
            print(f"{label}: {int(value)}")
        else:
            print(f"{label}: {value:.6f}")

def export_statistics(
    summaries: dict[str, dict[str, float]],
) -> None:
    OUTPUT_FILE.parent.mkdir(
        parents=True,
        exist_ok=True,
    )

    first_summary = next(iter(summaries.values()))

    fields = ["metric", *first_summary.keys()]

    with OUTPUT_FILE.open(
        "w",
        newline="",
        encoding="utf-8",
    ) as file:
        writer = csv.DictWriter(
            file,
            fieldnames=fields,
            lineterminator="\n",
        )

        writer.writeheader()

        for name, statistics in summaries.items():
            writer.writerow({
                "metric": name,
                **statistics,
            })

def main() -> None:
    results = load_results()

    require(
        len(results) == EXPECTED_EXPERIMENTS,
        "Unexpected experiment count",
    )

    seeds = [int(row["seed"]) for row in results]

    require(
        seeds == list(range(1, EXPECTED_EXPERIMENTS + 1)),
        "Unexpected random seed sequence",
    )

    for row in results:
        validate_pair(row)

    comparable = [
        row
        for row in results
        if row["savings_dollars"] != ""
        and row["savings_bps"] != ""
    ]

    require(
        len(comparable) == 100,
        "Baseline analysis requires 100 comparable pairs",
    )

    metrics = [
        "immediate_cost_dollars",
        "twap_cost_dollars",
        "savings_dollars",
        "immediate_cost_bps",
        "twap_cost_bps",
        "savings_bps",
    ]

    summaries = {}

    print("RiskBook | Statistical Execution Analysis")
    print(f"Validated observations: {len(results)}")
    print(f"Comparable pairs: {len(comparable)}")
    print(f"Bootstrap repetitions: {BOOTSTRAP_SAMPLES}")

    for metric in metrics:
        values = [
            float(row[metric])
            for row in comparable
        ]

        statistics = calculate_statistics(values)

        summaries[metric] = statistics

        print_statistics(metric, statistics)

    export_statistics(summaries)

    print()
    print(f"Statistics saved to {OUTPUT_FILE}")


if __name__ == "__main__":
    main()