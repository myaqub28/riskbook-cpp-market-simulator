"""Validate RiskBook baseline three-strategy experiment data."""

import csv
import sys
from collections import Counter, defaultdict
from decimal import Decimal, InvalidOperation, getcontext
from pathlib import Path


getcontext().prec = 40

EXPECTED_SEEDS = set(range(1, 101))

EXPECTED_STRATEGIES = {
    "Immediate",
    "TWAP",
    "POV",
}

EXPECTED_COLUMNS = [
    "seed",
    "strategy",
    "side",
    "parent_quantity",
    "warmup_seconds",
    "execution_seconds",
    "arrival_rate",
    "twap_slices",
    "pov_observations",
    "participation_bps",
    "executed_quantity",
    "unfilled_quantity",
    "child_order_count",
    "trade_count",
    "fill_rate",
    "fully_executed",
    "arrival_midpoint",
    "average_execution_price",
    "execution_cost_dollars",
    "execution_cost_bps",
    "external_traded_volume",
    "realized_participation_rate",
]

MONEY_TOLERANCE = Decimal("1e-8")
BPS_TOLERANCE = Decimal("1e-8")
RATE_TOLERANCE = Decimal("1e-12")


def require(condition, message):
    if not condition:
        raise ValueError(message)


def decimal_value(value, field):
    try:
        result = Decimal(value)
    except (InvalidOperation, TypeError) as error:
        raise ValueError(
            f"Invalid numeric value for {field}: {value}"
        ) from error

    require(
        result.is_finite(),
        f"Non-finite value for {field}: {value}",
    )

    return result


def check_close(actual, expected, tolerance, field):
    difference = abs(actual - expected)

    require(
        difference <= tolerance,
        (
            f"{field} mismatch: "
            f"actual={actual}, expected={expected}, "
            f"difference={difference}"
        ),
    )


def read_dataset(path):
    with path.open(
        "r",
        encoding="utf-8",
        newline="",
    ) as file:
        reader = csv.DictReader(file)

        require(
            reader.fieldnames == EXPECTED_COLUMNS,
            "Unexpected CSV column names or ordering",
        )

        rows = list(reader)

    require(
        len(rows) == 300,
        f"Expected 300 rows, received {len(rows)}",
    )

    return rows


def validate_configuration(row):
    require(row["side"] == "Buy", "Unexpected order side")

    require(
        int(row["parent_quantity"]) == 10000,
        "Unexpected parent quantity",
    )

    require(
        decimal_value(
            row["warmup_seconds"],
            "warmup_seconds",
        ) == Decimal("60"),
        "Unexpected warm-up duration",
    )

    require(
        decimal_value(
            row["execution_seconds"],
            "execution_seconds",
        ) == Decimal("120"),
        "Unexpected execution duration",
    )

    require(
        decimal_value(
            row["arrival_rate"],
            "arrival_rate",
        ) == Decimal("100"),
        "Unexpected arrival rate",
    )

    require(
        int(row["twap_slices"]) == 12,
        "Unexpected TWAP slice count",
    )

    require(
        int(row["pov_observations"]) == 12,
        "Unexpected POV observation count",
    )

    require(
        int(row["participation_bps"]) == 1000,
        "Unexpected participation target",
    )


def validate_quantities(row):
    requested = int(row["parent_quantity"])
    executed = int(row["executed_quantity"])
    unfilled = int(row["unfilled_quantity"])

    require(requested > 0, "Invalid requested quantity")
    require(executed >= 0, "Negative executed quantity")
    require(unfilled >= 0, "Negative unfilled quantity")

    require(
        executed + unfilled == requested,
        "Quantity conservation failure",
    )

    fill_rate = decimal_value(
        row["fill_rate"],
        "fill_rate",
    )

    expected_fill_rate = Decimal(executed) / Decimal(requested)

    check_close(
        fill_rate,
        expected_fill_rate,
        RATE_TOLERANCE,
        "Fill rate",
    )

    require(
        Decimal("0") <= fill_rate <= Decimal("1"),
        "Fill rate outside valid range",
    )

    require(
        row["fully_executed"] in {"0", "1"},
        "Invalid completion flag",
    )

    require(
        int(row["fully_executed"]) == int(unfilled == 0),
        "Incorrect completion flag",
    )


def validate_execution_counts(row):
    strategy = row["strategy"]

    children = int(row["child_order_count"])
    trades = int(row["trade_count"])
    executed = int(row["executed_quantity"])

    require(children >= 0, "Negative child order count")
    require(trades >= 0, "Negative trade count")

    if executed > 0:
        require(children > 0, "Execution without child orders")
        require(trades > 0, "Execution without trades")

    require(
        trades <= executed,
        "More trades than executed shares",
    )

    if strategy == "Immediate":
        require(
            children == 1,
            "Immediate execution must submit one child",
        )

    elif strategy == "TWAP":
        require(
            children == int(row["twap_slices"]),
            "Incorrect TWAP child count",
        )

    elif strategy == "POV":
        require(
            children <= int(row["pov_observations"]),
            "POV exceeded observation count",
        )


def validate_financial_metrics(row):
    executed = int(row["executed_quantity"])

    midpoint = decimal_value(
        row["arrival_midpoint"],
        "arrival_midpoint",
    )

    require(midpoint > 0, "Non-positive arrival midpoint")

    if executed == 0:
        for field in (
            "average_execution_price",
            "execution_cost_dollars",
            "execution_cost_bps",
        ):
            require(
                row[field] == "",
                f"Unexpected {field} for zero execution",
            )

        return

    average_price = decimal_value(
        row["average_execution_price"],
        "average_execution_price",
    )

    reported_cost = decimal_value(
        row["execution_cost_dollars"],
        "execution_cost_dollars",
    )

    reported_bps = decimal_value(
        row["execution_cost_bps"],
        "execution_cost_bps",
    )

    require(
        average_price > 0,
        "Non-positive average execution price",
    )

    direction = Decimal("1") if row["side"] == "Buy" else Decimal("-1")

    expected_cost = (
        direction
        * (average_price - midpoint)
        * Decimal(executed)
    )

    expected_bps = (
        expected_cost
        / (midpoint * Decimal(executed))
        * Decimal("10000")
    )

    check_close(
        reported_cost,
        expected_cost,
        MONEY_TOLERANCE,
        "Execution cost dollars",
    )

    check_close(
        reported_bps,
        expected_bps,
        BPS_TOLERANCE,
        "Execution cost basis points",
    )


def validate_participation(row):
    executed = int(row["executed_quantity"])
    volume = int(row["external_traded_volume"])

    require(volume >= 0, "Negative external volume")

    if volume == 0:
        require(
            row["realized_participation_rate"] == "",
            "Participation must be unavailable for zero volume",
        )

        if row["strategy"] == "POV":
            require(
                executed == 0,
                "POV executed without external volume",
            )

        return

    reported_rate = decimal_value(
        row["realized_participation_rate"],
        "realized_participation_rate",
    )

    expected_rate = Decimal(executed) / Decimal(volume)

    check_close(
        reported_rate,
        expected_rate,
        RATE_TOLERANCE,
        "Realized participation",
    )

    require(
        reported_rate >= 0,
        "Negative realized participation",
    )

    if row["strategy"] == "POV":
        participation_bps = int(row["participation_bps"])

        maximum_quantity = (
            volume * participation_bps
        ) // 10000

        require(
            executed <= maximum_quantity,
            "POV exceeded cumulative participation target",
        )


def validate_dataset(rows):
    groups = defaultdict(dict)
    strategy_counts = Counter()
    completed_counts = Counter()

    for line_number, row in enumerate(rows, start=2):
        try:
            require(
                None not in row and None not in row.values(),
                "Incorrect number of CSV fields",
            )

            seed = int(row["seed"])
            strategy = row["strategy"]

            require(
                seed in EXPECTED_SEEDS,
                f"Unexpected seed {seed}",
            )

            require(
                strategy in EXPECTED_STRATEGIES,
                f"Unexpected strategy {strategy}",
            )

            require(
                strategy not in groups[seed],
                f"Duplicate observation for seed {seed}",
            )

            validate_configuration(row)
            validate_quantities(row)
            validate_execution_counts(row)
            validate_financial_metrics(row)
            validate_participation(row)

            groups[seed][strategy] = row
            strategy_counts[strategy] += 1

            if row["fully_executed"] == "1":
                completed_counts[strategy] += 1

        except ValueError as error:
            raise ValueError(
                f"CSV line {line_number}: {error}"
            ) from error

    require(
        set(groups) == EXPECTED_SEEDS,
        "Missing or unexpected experiment seeds",
    )

    complete_triples = 0

    for seed, strategies in groups.items():
        require(
            set(strategies) == EXPECTED_STRATEGIES,
            f"Incomplete strategy group for seed {seed}",
        )

        midpoints = {
            decimal_value(
                row["arrival_midpoint"],
                "arrival_midpoint",
            )
            for row in strategies.values()
        }

        require(
            len(midpoints) == 1,
            f"Arrival midpoint mismatch for seed {seed}",
        )

        if all(
            row["fully_executed"] == "1"
            for row in strategies.values()
        ):
            complete_triples += 1

    for strategy in sorted(EXPECTED_STRATEGIES):
        require(
            strategy_counts[strategy] == 100,
            f"Incorrect observation count for {strategy}",
        )

    return strategy_counts, completed_counts, complete_triples


def main():
    if len(sys.argv) != 2:
        print(
            "Usage: python3 validate_strategy_experiments.py "
            "<dataset.csv>",
            file=sys.stderr,
        )
        return 1

    path = Path(sys.argv[1])

    try:
        rows = read_dataset(path)

        counts, completed, triples = validate_dataset(rows)

        print("RiskBook | Independent Strategy Validation")
        print()
        print(f"Dataset: {path}")
        print(f"Validated rows: {len(rows)}")
        print(f"Unique seeds: {len(EXPECTED_SEEDS)}")
        print(f"Fully completed triples: {triples}")
        print()

        for strategy in ("Immediate", "TWAP", "POV"):
            print(
                f"{strategy}: "
                f"{counts[strategy]} observations, "
                f"{completed[strategy]} completed"
            )

        print()
        print("Configuration validation: PASSED")
        print("Quantity conservation: PASSED")
        print("Execution count validation: PASSED")
        print("Financial calculations: PASSED")
        print("Participation accounting: PASSED")
        print("Matched experiment consistency: PASSED")
        print()
        print("All validation checks passed.")

        return 0

    except (OSError, ValueError, csv.Error) as error:
        print(
            f"Validation failed: {error}",
            file=sys.stderr,
        )
        return 1


if __name__ == "__main__":
    raise SystemExit(main())