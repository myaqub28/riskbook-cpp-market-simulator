import csv
import math

from pathlib import Path
from statistics import mean

from validate_execution_results import (
    load_results,
    require,
    require_close,
)

PROJECT_ROOT = Path(__file__).resolve().parent.parent

DATA_DIRECTORY = PROJECT_ROOT / "data" / "experiments"

OBSERVATIONS_FILE = (
    DATA_DIRECTORY / "order_size_observations.csv"
)

SUMMARY_FILE = (
    DATA_DIRECTORY / "order_size_summary.csv"
)

ORDER_SIZES = (
    100,
    250,
    500,
    1000,
    2500,
    5000,
    10000,
    25000,
    50000,
)

EXPECTED_SEEDS = 100

EXPECTED_OBSERVATIONS = len(ORDER_SIZES) * EXPECTED_SEEDS

WIN_TOLERANCE = 1e-9

def load_csv(path: Path) -> list[dict[str, str]]:
    require(
        path.is_file(),
        f"Missing dataset: {path}",
    )

    with path.open(newline="", encoding="utf-8") as file:
        reader = csv.DictReader(file)

        require(
            reader.fieldnames is not None,
            f"Missing CSV header: {path.name}",
        )

        require(
            len(reader.fieldnames) == 13,
            f"Incorrect column count: {path.name}",
        )

        require(
            len(set(reader.fieldnames)) == 13,
            f"Duplicate column names: {path.name}",
        )

        rows = list(reader)

    for row in rows:
        require(
            None not in row and None not in row.values(),
            f"Malformed CSV row: {path.name}",
        )

    return rows

def validate_observation(row: dict[str, str]) -> None:
    quantity = int(row["parent_quantity"])

    seed = int(row["seed"])

    context = f"Quantity {quantity}, seed {seed}"

    require(
        quantity in ORDER_SIZES,
        f"{context}: unexpected order quantity",
    )

    require(
        1 <= seed <= EXPECTED_SEEDS,
        f"{context}: invalid random seed",
    )

    for strategy in ("immediate", "twap"):
        executed = int(
            row[f"{strategy}_executed_quantity"]
        )

        fill_rate = float(
            row[f"{strategy}_fill_rate"]
        )

        require(
            0 <= executed <= quantity,
            f"{context}: invalid {strategy} executed quantity",
        )

        require(
            0.0 <= fill_rate <= 1.0,
            f"{context}: invalid {strategy} fill rate",
        )

        require_close(
            fill_rate,
            executed / quantity,
            f"{context}: incorrect {strategy} fill rate",
        )

        dollars = row[f"{strategy}_cost_dollars"]
        bps = row[f"{strategy}_cost_bps"]

        require(
            (dollars == "") == (bps == ""),
            f"{context}: inconsistent {strategy} costs",
        )

        if executed == 0:
            require(
                dollars == "" and bps == "",
                f"{context}: costs recorded without execution",
            )

        if dollars != "":
            require(
                math.isfinite(float(dollars))
                and math.isfinite(float(bps)),
                f"{context}: non-finite execution costs",
            )

    immediate_executed = int(
        row["immediate_executed_quantity"]
    )

    twap_executed = int(
        row["twap_executed_quantity"]
    )

    fully_filled = (
        immediate_executed == quantity
        and twap_executed == quantity
    )

    require(
        row["both_fully_filled"] in {"0", "1"},
        f"{context}: invalid completion indicator",
    )

    require(
        int(row["both_fully_filled"]) == int(fully_filled),
        f"{context}: incorrect completion indicator",
    )

    comparable = (
        fully_filled
        and row["immediate_cost_dollars"] != ""
        and row["twap_cost_dollars"] != ""
    )

    if not comparable:
        require(
            row["savings_dollars"] == ""
            and row["savings_bps"] == "",
            f"{context}: invalid savings comparison",
        )

        return

    expected_dollars = (
        float(row["immediate_cost_dollars"])
        - float(row["twap_cost_dollars"])
    )

    expected_bps = (
        float(row["immediate_cost_bps"])
        - float(row["twap_cost_bps"])
    )

    require_close(
        float(row["savings_dollars"]),
        expected_dollars,
        f"{context}: incorrect dollar savings",
    )

    require_close(
        float(row["savings_bps"]),
        expected_bps,
        f"{context}: incorrect basis point savings",
    )

def validate_summary(
    quantity: int,
    observations: list[dict[str, str]],
    summary: dict[str, str],
) -> None:
    context = f"Quantity {quantity}"

    require(
        len(observations) == EXPECTED_SEEDS,
        f"{context}: incorrect observation count",
    )

    require(
        int(summary["experiments"]) == len(observations),
        f"{context}: incorrect summary experiment count",
    )

    seeds = [
        int(row["seed"])
        for row in observations
    ]

    require(
        sorted(seeds) == list(range(1, EXPECTED_SEEDS + 1)),
        f"{context}: missing or duplicate seeds",
    )

    for strategy in ("immediate", "twap"):
        full_fills = sum(
            int(row[f"{strategy}_executed_quantity"])
            == quantity
            for row in observations
        )

        average_fill_rate = mean(
            float(row[f"{strategy}_fill_rate"])
            for row in observations
        )

        require(
            int(summary[f"{strategy}_full_fills"])
            == full_fills,
            f"{context}: incorrect {strategy} full fills",
        )

        require_close(
            float(summary[f"mean_{strategy}_fill_rate"]),
            average_fill_rate,
            f"{context}: incorrect {strategy} mean fill rate",
        )

    comparable = [
        row
        for row in observations
        if row["savings_dollars"] != ""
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

    expected_counts = {
        "comparable_pairs": len(comparable),
        "twap_wins": twap_wins,
        "immediate_wins": immediate_wins,
        "ties": ties,
    }

    for field, expected in expected_counts.items():
        require(
            int(summary[field]) == expected,
            f"{context}: incorrect {field}",
        )

    if not comparable:
        require(
            summary["twap_win_rate"] == ""
            and summary["mean_savings_dollars"] == ""
            and summary["mean_savings_bps"] == "",
            f"{context}: expected unavailable statistics",
        )

        return

    require_close(
        float(summary["twap_win_rate"]),
        twap_wins / len(comparable),
        f"{context}: incorrect TWAP win rate",
    )

    require_close(
        float(summary["mean_savings_dollars"]),
        mean(dollar_savings),
        f"{context}: incorrect mean dollar savings",
    )

    require_close(
        float(summary["mean_savings_bps"]),
        mean(bps_savings),
        f"{context}: incorrect mean basis point savings",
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
        "Invalid baseline dataset",
    )

    fields = (
        "immediate_executed_quantity",
        "twap_executed_quantity",
        "immediate_fill_rate",
        "twap_fill_rate",
        "immediate_cost_dollars",
        "twap_cost_dollars",
        "immediate_cost_bps",
        "twap_cost_bps",
        "savings_dollars",
        "savings_bps",
        "both_fully_filled",
    )

    for row in observations:
        seed = int(row["seed"])

        require(
            seed in baseline_by_seed,
            f"Missing baseline seed {seed}",
        )

        reference = baseline_by_seed[seed]

        require(
            int(reference["requested_quantity"])
            == int(row["parent_quantity"]),
            f"Seed {seed}: baseline quantity mismatch",
        )

        for field in fields:
            require(
                row[field] == reference[field],
                f"Seed {seed}: baseline mismatch in {field}",
            )

def main() -> None:
    observations = load_csv(OBSERVATIONS_FILE)

    summaries = load_csv(SUMMARY_FILE)

    require(
        len(observations) == EXPECTED_OBSERVATIONS,
        "Incorrect total observation count",
    )

    require(
        len(summaries) == len(ORDER_SIZES),
        "Incorrect summary row count",
    )

    summary_by_quantity = {
        int(row["parent_quantity"]): row
        for row in summaries
    }

    require(
        set(summary_by_quantity) == set(ORDER_SIZES),
        "Missing or duplicate summary quantities",
    )

    for row in observations:
        validate_observation(row)

    print("RiskBook | Order Size Sensitivity Validation")
    print()

    total_comparable = 0
    total_twap_wins = 0
    total_immediate_wins = 0
    total_ties = 0

    for quantity in ORDER_SIZES:
        group = [
            row
            for row in observations
            if int(row["parent_quantity"]) == quantity
        ]

        summary = summary_by_quantity[quantity]

        validate_summary(quantity, group, summary)

        if quantity == 10000:
            validate_baseline(group)

        total_comparable += int(summary["comparable_pairs"])

        total_twap_wins += int(summary["twap_wins"])

        total_immediate_wins += int(summary["immediate_wins"])

        total_ties += int(summary["ties"])

        print(
            f"Quantity {quantity:>6,} | "
            f"Observations {len(group):>3} | "
            f"Comparable {summary['comparable_pairs']:>3} | "
            "PASSED"
        )

    print()
    print(f"Total observations: {len(observations)}")
    print(f"Comparable pairs: {total_comparable}")

    print(
        f"Incomplete or unavailable pairs: "
        f"{len(observations) - total_comparable}"
    )

    print(f"TWAP wins: {total_twap_wins}")
    print(f"Immediate wins: {total_immediate_wins}")
    print(f"Ties: {total_ties}")

    print()
    print("All 100 baseline observations reproduced.")
    print("All sensitivity validation checks passed.")


if __name__ == "__main__":
    main()

