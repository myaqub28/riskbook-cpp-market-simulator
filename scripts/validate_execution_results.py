import csv
import math

from pathlib import Path
from statistics import mean

PROJECT_ROOT = Path(__file__).resolve().parent.parent

DATA_FILE = (
    PROJECT_ROOT
    / "data"
    / "experiments"
    / "execution_comparison.csv"
)

EXPECTED_EXPERIMENTS = 100
EXPECTED_QUANTITY = 10000

ABSOLUTE_TOLERANCE = 1e-8

def require(condition: bool, message: str) -> None:
    if not condition:
        raise ValueError(message)
def require_close(
    actual: float,
    expected: float,
    message: str,
) -> None:
    require(
        math.isclose(
            actual,
            expected,
            rel_tol=0.0,
            abs_tol=ABSOLUTE_TOLERANCE,
        ),
        f"{message}: expected {expected}, received {actual}",
    )

def load_results() -> list[dict[str, str]]:
    require(
        DATA_FILE.is_file(),
        f"Dataset does not exist: {DATA_FILE}",
    )

    with DATA_FILE.open(newline="", encoding="utf-8") as file:
        reader = csv.DictReader(file)

        require(
            reader.fieldnames is not None,
            "Missing CSV header",
        )

        require(
            len(reader.fieldnames) == 18,
            "Expected exactly 18 CSV columns",
        )

        require(
            len(set(reader.fieldnames)) == 18,
            "Duplicate CSV column names",
        )

        return list(reader)
def validate_strategy(
    row: dict[str, str],
    strategy: str,
    seed: int,
) -> None:
    requested = int(row["requested_quantity"])

    executed = int(
        row[f"{strategy}_executed_quantity"]
    )

    fill_rate = float(
        row[f"{strategy}_fill_rate"]
    )

    trade_count = int(
        row[f"{strategy}_trade_count"]
    )

    require(
        0 <= executed <= requested,
        f"Seed {seed}: invalid {strategy} executed quantity",
    )

    require(
        0.0 <= fill_rate <= 1.0,
        f"Seed {seed}: invalid {strategy} fill rate",
    )

    require(
        0 <= trade_count <= executed,
        f"Seed {seed}: invalid {strategy} trade count",
    )

    require(
        (trade_count > 0) == (executed > 0),
        f"Seed {seed}: inconsistent {strategy} trade count",
    )

    require_close(
        fill_rate,
        executed / requested,
        f"Seed {seed}: incorrect {strategy} fill rate",
    )

    average_field = row[f"{strategy}_average_price"]

    cost_field = row[f"{strategy}_cost_dollars"]

    bps_field = row[f"{strategy}_cost_bps"]

    if executed == 0:
        require(
            average_field == ""
            and cost_field == ""
            and bps_field == "",
            f"Seed {seed}: measurements exist without fills",
        )

        return

    average_price = float(average_field)

    require(
        math.isfinite(average_price) and average_price > 0,
        f"Seed {seed}: invalid {strategy} average price",
    )

    if row["arrival_midpoint"] == "":
        require(
            cost_field == "" and bps_field == "",
            f"Seed {seed}: cost exists without arrival midpoint",
        )

        return

    midpoint = float(row["arrival_midpoint"])

    require(
        math.isfinite(midpoint) and midpoint > 0,
        f"Seed {seed}: invalid arrival midpoint",
    )

    cost_dollars = float(cost_field)
    cost_bps = float(bps_field)

    price_difference = average_price - midpoint

    expected_dollars = price_difference * executed

    expected_bps = (
        price_difference / midpoint * 10000.0
    )

    require_close(
        cost_dollars,
        expected_dollars,
        f"Seed {seed}: incorrect {strategy} dollar cost",
    )

    require_close(
        cost_bps,
        expected_bps,
        f"Seed {seed}: incorrect {strategy} basis point cost",
    )

def validate_pair(row: dict[str, str]) -> None:
    seed = int(row["seed"])

    requested = int(row["requested_quantity"])

    require(
        requested == EXPECTED_QUANTITY,
        f"Seed {seed}: incorrect parent quantity",
    )

    validate_strategy(row, "immediate", seed)
    validate_strategy(row, "twap", seed)

    immediate_quantity = int(
        row["immediate_executed_quantity"]
    )

    twap_quantity = int(
        row["twap_executed_quantity"]
    )

    fully_filled = (
        immediate_quantity == requested
        and twap_quantity == requested
    )

    require(
        row["both_fully_filled"] in {"0", "1"},
        f"Seed {seed}: invalid completion indicator",
    )

    require(
        int(row["both_fully_filled"]) == int(fully_filled),
        f"Seed {seed}: incorrect full-fill indicator",
    )

    if not fully_filled or row["arrival_midpoint"] == "":
        require(
            row["savings_dollars"] == ""
            and row["savings_bps"] == "",
            f"Seed {seed}: invalid savings comparison",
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
        f"Seed {seed}: incorrect dollar savings",
    )

    require_close(
        float(row["savings_bps"]),
        expected_bps,
        f"Seed {seed}: incorrect basis point savings",
    )

def main() -> None:
    results = load_results()

    require(
        len(results) == EXPECTED_EXPERIMENTS,
        "Incorrect number of experiments",
    )

    seeds = [int(row["seed"]) for row in results]

    require(
        len(set(seeds)) == len(seeds),
        "Duplicate random seeds detected",
    )

    require(
        seeds == list(range(1, EXPECTED_EXPERIMENTS + 1)),
        "Missing or incorrectly ordered random seeds",
    )

    for row in results:
        require(
            None not in row and None not in row.values(),
            "Malformed CSV row",
        )

        validate_pair(row)

    dollar_savings = [
        float(row["savings_dollars"])
        for row in results
        if row["savings_dollars"] != ""
    ]

    bps_savings = [
        float(row["savings_bps"])
        for row in results
        if row["savings_bps"] != ""
    ]

    require(
        len(dollar_savings) == len(bps_savings),
        "Inconsistent savings observation counts",
    )

    require(
        len(dollar_savings) > 0,
        "No comparable observations",
    )

    twap_wins = sum(
        value > 1e-9 for value in dollar_savings
    )

    immediate_wins = sum(
        value < -1e-9 for value in dollar_savings
    )

    ties = (
        len(dollar_savings)
        - twap_wins
        - immediate_wins
    )

    print("RiskBook | Independent Dataset Validation")
    print()

    print(f"Experiments validated: {len(results)}")
    print(f"Unique seeds: {len(set(seeds))}")
    print(f"Comparable pairs: {len(dollar_savings)}")

    print(f"TWAP wins: {twap_wins}")
    print(f"Immediate wins: {immediate_wins}")
    print(f"Ties: {ties}")

    print(
        f"Mean dollar savings: {mean(dollar_savings):.6f}"
    )

    print(
        f"Mean basis point savings: {mean(bps_savings):.6f}"
    )

    print(
        f"Minimum dollar savings: {min(dollar_savings):.6f}"
    )

    print(
        f"Maximum dollar savings: {max(dollar_savings):.6f}"
    )

    print()
    print("All dataset validation checks passed.")


if __name__ == "__main__":
    main()