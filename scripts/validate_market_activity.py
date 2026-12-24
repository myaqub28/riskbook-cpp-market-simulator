import csv
import math

from collections import defaultdict
from pathlib import Path
from statistics import mean

from validate_execution_results import (
    load_results,
    require,
    require_close,
    validate_pair,
)

PROJECT_ROOT = Path(__file__).resolve().parent.parent

DATA_DIRECTORY = PROJECT_ROOT / "data" / "experiments"

OBSERVATIONS_FILE = (
    DATA_DIRECTORY / "market_activity_observations.csv"
)

SUMMARY_FILE = (
    DATA_DIRECTORY / "market_activity_summary.csv"
)

ARRIVAL_RATES = (10, 25, 50, 100, 200)

EXECUTION_DURATIONS = (15, 30, 60, 120, 240)

EXPECTED_SEEDS = 100

EXPECTED_QUANTITY = 10000

EXPECTED_SLICES = 12

EXPECTED_WARMUP = 60

WIN_TOLERANCE = 1e-9

EXPECTED_OBSERVATIONS = (
    len(ARRIVAL_RATES)
    * len(EXECUTION_DURATIONS)
    * EXPECTED_SEEDS
)

def load_observations() -> list[dict[str, str]]:
    require(
        OBSERVATIONS_FILE.is_file(),
        "Market activity dataset is missing",
    )

    with OBSERVATIONS_FILE.open(
        newline="",
        encoding="utf-8",
    ) as file:
        reader = csv.DictReader(file)

        require(
            reader.fieldnames is not None,
            "Missing CSV header",
        )

        require(
            len(reader.fieldnames) == 22,
            "Expected 22 CSV columns",
        )

        require(
            len(set(reader.fieldnames)) == 22,
            "Duplicate CSV column names",
        )

        rows = list(reader)

    require(
        len(rows) == EXPECTED_OBSERVATIONS,
        "Incorrect observation count",
    )

    for row in rows:
        require(
            None not in row and None not in row.values(),
            "Malformed market activity CSV row",
        )

    return rows

def validate_observation(row: dict[str, str]) -> None:
    rate = int(row["arrival_rate"])

    duration = int(row["execution_duration"])

    seed = int(row["seed"])

    context = (
        f"Rate {rate}, duration {duration}, seed {seed}"
    )

    require(
        rate in ARRIVAL_RATES,
        f"{context}: unexpected arrival rate",
    )

    require(
        duration in EXECUTION_DURATIONS,
        f"{context}: unexpected execution duration",
    )

    require(
        1 <= seed <= EXPECTED_SEEDS,
        f"{context}: invalid seed",
    )

    require(
        int(row["parent_quantity"]) == EXPECTED_QUANTITY,
        f"{context}: incorrect parent quantity",
    )

    require(
        int(row["twap_slices"]) == EXPECTED_SLICES,
        f"{context}: incorrect TWAP slice count",
    )

    require_close(
        float(row["warmup_seconds"]),
        EXPECTED_WARMUP,
        f"{context}: incorrect warm-up duration",
    )

    normalized = dict(row)

    normalized["requested_quantity"] = row["parent_quantity"]

    try:
        validate_pair(normalized)
    except ValueError as error:
        raise ValueError(
            f"{context}: {error}"
        ) from error

def group_observations(
    rows: list[dict[str, str]],
) -> dict[tuple[int, int], list[dict[str, str]]]:
    groups = defaultdict(list)

    for row in rows:
        rate = int(row["arrival_rate"])

        duration = int(row["execution_duration"])

        groups[(rate, duration)].append(row)

    expected_groups = {
        (rate, duration)
        for rate in ARRIVAL_RATES
        for duration in EXECUTION_DURATIONS
    }

    require(
        set(groups) == expected_groups,
        "Missing or unexpected experimental configurations",
    )

    for key, observations in groups.items():
        seeds = sorted(
            int(row["seed"])
            for row in observations
        )

        require(
            seeds == list(range(1, EXPECTED_SEEDS + 1)),
            f"Missing or duplicate seeds in configuration {key}",
        )

    return dict(groups)

def validate_immediate_consistency(
    rows: list[dict[str, str]],
) -> None:
    groups = defaultdict(set)

    fields = (
        "arrival_midpoint",
        "immediate_executed_quantity",
        "immediate_fill_rate",
        "immediate_trade_count",
        "immediate_average_price",
        "immediate_cost_dollars",
        "immediate_cost_bps",
    )

    for row in rows:
        key = (
            int(row["arrival_rate"]),
            int(row["seed"]),
        )

        measurements = tuple(
            row[field]
            for field in fields
        )

        groups[key].add(measurements)

    require(
        len(groups) == len(ARRIVAL_RATES) * EXPECTED_SEEDS,
        "Incorrect immediate execution control count",
    )

    for key, measurements in groups.items():
        require(
            len(measurements) == 1,
            f"Inconsistent immediate execution results: {key}",
        )

def validate_baseline(
    observations: list[dict[str, str]],
) -> None:
    baseline = load_results()

    baseline_by_seed = {
        int(row["seed"]): row
        for row in baseline
    }

    require(
        len(baseline) == EXPECTED_SEEDS
        and len(baseline_by_seed) == EXPECTED_SEEDS,
        "Invalid original baseline dataset",
    )

    require(
        len(observations) == EXPECTED_SEEDS,
        "Invalid activity baseline observation count",
    )

    for row in observations:
        seed = int(row["seed"])

        require(
            seed in baseline_by_seed,
            f"Missing baseline seed {seed}",
        )

        reference = baseline_by_seed[seed]

        normalized = dict(row)

        normalized["requested_quantity"] = (
            row["parent_quantity"]
        )

        for field, expected in reference.items():
            require(
                normalized[field] == expected,
                f"Baseline mismatch at seed {seed}, field {field}",
            )

def summarize_configuration(
    rate: int,
    duration: int,
    observations: list[dict[str, str]],
) -> dict[str, int | float | None]:
    count = len(observations)

    immediate_full = sum(
        int(row["immediate_executed_quantity"])
        == EXPECTED_QUANTITY
        for row in observations
    )

    twap_full = sum(
        int(row["twap_executed_quantity"])
        == EXPECTED_QUANTITY
        for row in observations
    )

    immediate_fill_rate = mean(
        float(row["immediate_fill_rate"])
        for row in observations
    )

    twap_fill_rate = mean(
        float(row["twap_fill_rate"])
        for row in observations
    )

    comparable = [
        row
        for row in observations
        if row["savings_dollars"] != ""
        and row["savings_bps"] != ""
    ]

    dollar_savings = [
        float(row["savings_dollars"])
        for row in comparable
    ]

    bps_savings = [
        float(row["savings_bps"])
        for row in comparable
    ]

    twap_wins = sum(
        value > WIN_TOLERANCE
        for value in dollar_savings
    )

    immediate_wins = sum(
        value < -WIN_TOLERANCE
        for value in dollar_savings
    )

    ties = len(comparable) - twap_wins - immediate_wins

    return {
        "arrival_rate": rate,
        "execution_duration": duration,
        "experiments": count,
        "immediate_full_fills": immediate_full,
        "twap_full_fills": twap_full,
        "immediate_completion_rate": immediate_full / count,
        "twap_completion_rate": twap_full / count,
        "mean_immediate_fill_rate": immediate_fill_rate,
        "mean_twap_fill_rate": twap_fill_rate,
        "comparable_pairs": len(comparable),
        "twap_wins": twap_wins,
        "immediate_wins": immediate_wins,
        "ties": ties,
        "twap_win_rate": (
            twap_wins / len(comparable)
            if comparable
            else None
        ),
        "mean_savings_dollars": (
            mean(dollar_savings)
            if comparable
            else None
        ),
        "mean_savings_bps": (
            mean(bps_savings)
            if comparable
            else None
        ),
    }

def export_summary(
    summaries: list[dict[str, int | float | None]],
) -> None:
    require(
        len(summaries) == 25,
        "Expected 25 configuration summaries",
    )

    with SUMMARY_FILE.open(
        "w",
        newline="",
        encoding="utf-8",
    ) as file:
        writer = csv.DictWriter(
            file,
            fieldnames=list(summaries[0]),
            lineterminator="\n",
        )

        writer.writeheader()

        writer.writerows(summaries)

def main() -> None:
    rows = load_observations()

    for row in rows:
        validate_observation(row)

    groups = group_observations(rows)

    validate_immediate_consistency(rows)

    validate_baseline(groups[(100, 120)])

    print("RiskBook | Market Activity Validation")
    print()

    summaries = []

    for (rate, duration), observations in sorted(groups.items()):
        summary = summarize_configuration(
            rate,
            duration,
            observations,
        )

        summaries.append(summary)

        print(
            f"Rate {rate:>3} | "
            f"Duration {duration:>3}s | "
            f"Comparable {summary['comparable_pairs']:>3} | "
            "PASSED"
        )

    total_comparable = sum(
        summary["comparable_pairs"]
        for summary in summaries
    )

    total_twap_wins = sum(
        summary["twap_wins"]
        for summary in summaries
    )

    total_immediate_wins = sum(
        summary["immediate_wins"]
        for summary in summaries
    )

    total_ties = sum(
        summary["ties"]
        for summary in summaries
    )

    export_summary(summaries)

    print()

    print(f"Validated observations: {len(rows)}")

    print(f"Experimental configurations: {len(groups)}")

    print(f"Comparable pairs: {total_comparable}")

    print(
        f"Incomplete or unavailable pairs: "
        f"{len(rows) - total_comparable}"
    )

    print(f"TWAP wins: {total_twap_wins}")

    print(f"Immediate wins: {total_immediate_wins}")

    print(f"Ties: {total_ties}")

    print()

    print("All baseline observations reproduced.")

    print("Immediate execution consistency verified.")

    print("All market activity validation checks passed.")

    print(f"Summary saved to {SUMMARY_FILE}")


if __name__ == "__main__":
    main()