import csv
import statistics
from pathlib import Path


ROOT = Path(__file__).resolve().parent.parent

RESULTS_DIRECTORY = ROOT / "benchmarks" / "results"

EXPECTED_EVENTS = [
    10_000,
    50_000,
    100_000,
    250_000,
    500_000,
    1_000_000,
]

EXPECTED_REPETITIONS = 5

EXPECTED_SEED = 42

def load_results(filename: str) -> dict:
    path = RESULTS_DIRECTORY / filename

    results = {}

    with path.open(
        "r",
        newline="",
        encoding="utf-8",
    ) as file:
        reader = csv.DictReader(file)

        for row in reader:
            events = int(row["events"])
            repetition = int(row["repetition"])
            seed = int(row["seed"])

            if events not in EXPECTED_EVENTS:
                raise ValueError(
                    f"Unexpected event count: {events}"
                )

            if seed != EXPECTED_SEED:
                raise ValueError(
                    f"Unexpected seed: {seed}"
                )

            if not 1 <= repetition <= EXPECTED_REPETITIONS:
                raise ValueError(
                    f"Invalid repetition: {repetition}"
                )

            key = (events, repetition)

            if key in results:
                raise ValueError(
                    f"Duplicate measurement: {key}"
                )

            results[key] = row

    expected_count = (
        len(EXPECTED_EVENTS) * EXPECTED_REPETITIONS
    )

    if len(results) != expected_count:
        raise ValueError(
            f"Expected {expected_count} measurements, "
            f"found {len(results)}"
        )

    return results

def verify_equivalence(
    baseline: dict,
    optimized: dict,
) -> None:
    if baseline.keys() != optimized.keys():
        raise ValueError(
            "Benchmark configurations do not match"
        )

    fields = [
        "events",
        "seed",
        "active_orders",
        "trades",
        "traded_volume",
        "limit_orders",
        "market_orders",
        "cancellations",
    ]

    for key in baseline:
        for field in fields:
            original_value = baseline[key][field]
            optimized_value = optimized[key][field]

            if original_value != optimized_value:
                raise RuntimeError(
                    f"Mismatch at {key} for {field}: "
                    f"{original_value} != {optimized_value}"
                )

def compare_workload(
    events: int,
    baseline: dict,
    optimized: dict,
) -> dict:
    baseline_runs = [
        baseline[(events, repetition)]
        for repetition in range(
            1, EXPECTED_REPETITIONS + 1
        )
    ]

    optimized_runs = [
        optimized[(events, repetition)]
        for repetition in range(
            1, EXPECTED_REPETITIONS + 1
        )
    ]

    baseline_times = [
        float(row["runtime_seconds"])
        for row in baseline_runs
    ]

    optimized_times = [
        float(row["runtime_seconds"])
        for row in optimized_runs
    ]

    baseline_throughputs = [
        float(row["events_per_second"])
        for row in baseline_runs
    ]

    optimized_throughputs = [
        float(row["events_per_second"])
        for row in optimized_runs
    ]

    baseline_median = statistics.median(
        baseline_times
    )

    optimized_median = statistics.median(
        optimized_times
    )

    if baseline_median <= 0 or optimized_median <= 0:
        raise ValueError(
            "Runtime must be positive"
        )

    speedup = baseline_median / optimized_median

    reduction = (
        1 - optimized_median / baseline_median
    ) * 100

    return {
        "events": events,
        "repetitions": EXPECTED_REPETITIONS,
        "baseline_median_seconds": baseline_median,
        "optimized_median_seconds": optimized_median,
        "speedup": speedup,
        "runtime_reduction_percent": reduction,
        "baseline_median_throughput": statistics.median(
            baseline_throughputs
        ),
        "optimized_median_throughput": statistics.median(
            optimized_throughputs
        ),
        "financial_metrics_match": True,
    }

def save_comparison(rows: list[dict]) -> None:
    path = RESULTS_DIRECTORY / "performance_comparison.csv"

    with path.open(
        "w",
        newline="",
        encoding="utf-8",
    ) as file:
        writer = csv.DictWriter(
            file,
            fieldnames=list(rows[0].keys()),
            lineterminator="\n",
        )

        writer.writeheader()
        writer.writerows(rows)

def print_comparison(rows: list[dict]) -> None:
    print("\nRiskBook Performance Comparison")
    print("=" * 78)

    print(
        f"{'Events':>12}"
        f"{'Baseline (s)':>16}"
        f"{'Optimized (s)':>16}"
        f"{'Speedup':>14}"
        f"{'Reduction':>14}"
    )

    print("-" * 78)

    for row in rows:
        print(
            f"{row['events']:>12,}"
            f"{row['baseline_median_seconds']:>16.6f}"
            f"{row['optimized_median_seconds']:>16.6f}"
            f"{row['speedup']:>13.2f}x"
            f"{row['runtime_reduction_percent']:>13.2f}%"
        )

    print("=" * 78)

    print("\nRecorded financial metrics match.")
    print("All benchmark configurations verified.")

def main() -> None:
    baseline = load_results("baseline_raw.csv")

    optimized = load_results("optimized_raw.csv")

    verify_equivalence(baseline, optimized)

    comparisons = [
        compare_workload(events, baseline, optimized)
        for events in EXPECTED_EVENTS
    ]

    save_comparison(comparisons)

    print_comparison(comparisons)

    print(
        "\nSaved results to "
        "benchmarks/results/performance_comparison.csv"
    )


if __name__ == "__main__":
    main()
