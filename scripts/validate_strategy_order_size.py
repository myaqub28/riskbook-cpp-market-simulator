import csv
import sys

from collections import defaultdict
from decimal import Decimal
from pathlib import Path

from validate_strategy_experiments import (
    EXPECTED_COLUMNS,
    EXPECTED_SEEDS,
    EXPECTED_STRATEGIES,
    decimal_value,
    read_dataset,
    require,
    validate_configuration,
    validate_dataset,
    validate_execution_counts,
    validate_financial_metrics,
    validate_participation,
    validate_quantities,
)


DATA_DIRECTORY = (
    Path(__file__).resolve().parents[1]
    / "data"
    / "experiments"
)

ORDER_SIZE_PATH = DATA_DIRECTORY / "strategy_order_size.csv"

BASELINE_PATH = DATA_DIRECTORY / "strategy_baseline.csv"

REFERENCE_PATH = DATA_DIRECTORY / "order_size_observations.csv"

BASELINE_QUANTITY = 10000

EXPECTED_QUANTITIES = (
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

EXPECTED_ROWS = (
    len(EXPECTED_QUANTITIES)
    * len(EXPECTED_SEEDS)
    * len(EXPECTED_STRATEGIES)
)

REFERENCE_COLUMNS = [
    "parent_quantity",
    "seed",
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
]

REFERENCE_TOLERANCE = Decimal("1e-8")


def read_order_size_dataset(path):
    with path.open(
        "r",
        encoding="utf-8",
        newline="",
    ) as file:
        reader = csv.DictReader(file)

        require(
            reader.fieldnames == EXPECTED_COLUMNS,
            "Unexpected order-size CSV schema",
        )

        rows = list(reader)

    require(
        len(rows) == EXPECTED_ROWS,
        (
            f"Expected {EXPECTED_ROWS} observations, "
            f"received {len(rows)}"
        ),
    )

    return rows


def validate_order_size_configuration(row):
    quantity = int(row["parent_quantity"])

    require(
        quantity in EXPECTED_QUANTITIES,
        f"Unexpected parent quantity {quantity}",
    )

    require(
        int(row["participation_bps"]) == 1000,
        "Expected a 10% POV participation target",
    )

    baseline_configuration = dict(row)

    baseline_configuration["parent_quantity"] = str(
        BASELINE_QUANTITY
    )

    validate_configuration(baseline_configuration)


def validate_observations(rows):
    groups = defaultdict(lambda: defaultdict(dict))

    require(
        len(rows) == EXPECTED_ROWS,
        "Incorrect observation count",
    )

    for line_number, row in enumerate(rows, start=2):
        try:
            require(
                None not in row
                and None not in row.values(),
                "Malformed CSV row",
            )

            quantity = int(row["parent_quantity"])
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
                strategy not in groups[quantity][seed],
                (
                    f"Duplicate observation for "
                    f"quantity={quantity}, seed={seed}, "
                    f"strategy={strategy}"
                ),
            )

            validate_order_size_configuration(row)
            validate_quantities(row)
            validate_execution_counts(row)
            validate_financial_metrics(row)
            validate_participation(row)

            groups[quantity][seed][strategy] = row

        except (ValueError, KeyError, TypeError) as error:
            raise ValueError(
                f"CSV line {line_number}: {error}"
            ) from error

    return groups


def validate_matched_groups(groups):
    require(
        set(groups) == set(EXPECTED_QUANTITIES),
        "Missing or unexpected parent quantities",
    )

    for quantity, experiments in groups.items():
        require(
            set(experiments) == EXPECTED_SEEDS,
            f"Unexpected seed coverage at quantity={quantity}",
        )

        for seed, strategies in experiments.items():
            require(
                set(strategies) == EXPECTED_STRATEGIES,
                (
                    f"Incomplete strategy group at "
                    f"quantity={quantity}, seed={seed}"
                ),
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
                (
                    f"Arrival midpoint mismatch at "
                    f"quantity={quantity}, seed={seed}"
                ),
            )


def validate_arrival_midpoints(groups):
    for seed in sorted(EXPECTED_SEEDS):
        midpoints = {
            decimal_value(
                groups[quantity][seed]["Immediate"][
                    "arrival_midpoint"
                ],
                "arrival_midpoint",
            )
            for quantity in EXPECTED_QUANTITIES
        }

        require(
            len(midpoints) == 1,
            (
                f"Arrival midpoint changed across "
                f"parent quantities for seed={seed}"
            ),
        )


def validate_embedded_baseline(groups, baseline_path):
    baseline_rows = read_dataset(baseline_path)

    validate_dataset(baseline_rows)

    for row in baseline_rows:
        seed = int(row["seed"])
        strategy = row["strategy"]

        embedded = groups[BASELINE_QUANTITY][seed][strategy]

        require(
            embedded == row,
            (
                f"Embedded baseline mismatch for "
                f"seed={seed}, strategy={strategy}"
            ),
        )


def validate_pov_capacity(groups):
    capacity_matches = 0
    observations = 0

    for quantity in EXPECTED_QUANTITIES:
        for seed in sorted(EXPECTED_SEEDS):
            row = groups[quantity][seed]["POV"]

            volume = int(row["external_traded_volume"])
            rate = int(row["participation_bps"])
            executed = int(row["executed_quantity"])

            capacity = min(
                quantity,
                (volume * rate) // 10000,
            )

            require(
                executed <= capacity,
                (
                    f"POV capacity exceeded at "
                    f"quantity={quantity}, seed={seed}"
                ),
            )

            if executed == capacity:
                capacity_matches += 1

            observations += 1

    return capacity_matches, observations


def compare_reference_value(
    actual,
    expected,
    field,
    quantity,
    seed,
):
    if actual == "" or expected == "":
        require(
            actual == expected,
            (
                f"Availability mismatch for {field} at "
                f"quantity={quantity}, seed={seed}"
            ),
        )

        return

    actual_value = decimal_value(actual, field)

    expected_value = decimal_value(expected, field)

    require(
        abs(actual_value - expected_value)
        <= REFERENCE_TOLERANCE,
        (
            f"Reference mismatch for {field} at "
            f"quantity={quantity}, seed={seed}: "
            f"{actual_value} vs {expected_value}"
        ),
    )


def validate_reference_dataset(groups, reference_path):
    with reference_path.open(
        "r",
        encoding="utf-8",
        newline="",
    ) as file:
        reader = csv.DictReader(file)

        require(
            reader.fieldnames == REFERENCE_COLUMNS,
            "Unexpected reference CSV schema",
        )

        reference_rows = list(reader)

    expected_pairs = {
        (quantity, seed)
        for quantity in EXPECTED_QUANTITIES
        for seed in EXPECTED_SEEDS
    }

    require(
        len(reference_rows) == len(expected_pairs),
        "Incorrect reference observation count",
    )

    observed_pairs = set()
    comparable_pairs = 0

    for row in reference_rows:
        require(
            None not in row
            and None not in row.values(),
            "Malformed reference CSV row",
        )

        quantity = int(row["parent_quantity"])
        seed = int(row["seed"])

        key = (quantity, seed)

        require(
            key in expected_pairs,
            f"Unexpected reference observation {key}",
        )

        require(
            key not in observed_pairs,
            f"Duplicate reference observation {key}",
        )

        observed_pairs.add(key)

        strategies = groups[quantity][seed]

        for strategy, prefix in (
            ("Immediate", "immediate"),
            ("TWAP", "twap"),
        ):
            current = strategies[strategy]

            require(
                int(current["executed_quantity"])
                == int(row[f"{prefix}_executed_quantity"]),
                (
                    f"Executed quantity mismatch for "
                    f"{strategy} at quantity={quantity}, "
                    f"seed={seed}"
                ),
            )

            fields = (
                ("fill_rate", "fill_rate"),
                ("execution_cost_dollars", "cost_dollars"),
                ("execution_cost_bps", "cost_bps"),
            )

            for current_field, reference_field in fields:
                compare_reference_value(
                    current[current_field],
                    row[f"{prefix}_{reference_field}"],
                    f"{strategy} {reference_field}",
                    quantity,
                    seed,
                )

        immediate = strategies["Immediate"]
        twap = strategies["TWAP"]

        both_completed = (
            immediate["fully_executed"] == "1"
            and twap["fully_executed"] == "1"
        )

        require(
            row["both_fully_filled"]
            == str(int(both_completed)),
            (
                f"Reference completion mismatch at "
                f"quantity={quantity}, seed={seed}"
            ),
        )

        if not both_completed:
            require(
                row["savings_dollars"] == ""
                and row["savings_bps"] == "",
                (
                    f"Unexpected savings for incomplete "
                    f"pair at quantity={quantity}, seed={seed}"
                ),
            )

            continue

        comparable_pairs += 1

        for cost_field, savings_field in (
            ("execution_cost_dollars", "savings_dollars"),
            ("execution_cost_bps", "savings_bps"),
        ):
            savings = (
                decimal_value(
                    immediate[cost_field],
                    cost_field,
                )
                - decimal_value(
                    twap[cost_field],
                    cost_field,
                )
            )

            compare_reference_value(
                str(savings),
                row[savings_field],
                savings_field,
                quantity,
                seed,
            )

    require(
        observed_pairs == expected_pairs,
        "Missing reference observations",
    )

    return len(observed_pairs), comparable_pairs


def print_completion_summary(groups):
    print()
    print(
        f"{'Quantity':>10}"
        f"{'Immediate':>14}"
        f"{'TWAP':>12}"
        f"{'POV':>12}"
        f"{'All three':>14}"
    )

    print("-" * 62)

    total_completed = 0

    for quantity in EXPECTED_QUANTITIES:
        experiments = groups[quantity]

        counts = {
            strategy: sum(
                int(strategies[strategy]["fully_executed"])
                for strategies in experiments.values()
            )
            for strategy in EXPECTED_STRATEGIES
        }

        all_completed = sum(
            all(
                row["fully_executed"] == "1"
                for row in strategies.values()
            )
            for strategies in experiments.values()
        )

        total_completed += all_completed

        print(
            f"{quantity:>10,}"
            f"{counts['Immediate']:>14}"
            f"{counts['TWAP']:>12}"
            f"{counts['POV']:>12}"
            f"{all_completed:>14}"
        )

    print()
    print(f"Fully completed triples: {total_completed}")


def validate_order_size_dataset(
    path=ORDER_SIZE_PATH,
    baseline_path=BASELINE_PATH,
    reference_path=REFERENCE_PATH,
):
    rows = read_order_size_dataset(path)

    groups = validate_observations(rows)

    validate_matched_groups(groups)
    validate_arrival_midpoints(groups)
    validate_embedded_baseline(groups, baseline_path)
    validate_pov_capacity(groups)
    validate_reference_dataset(groups, reference_path)

    return groups


def main():
    if len(sys.argv) > 2:
        print(
            "Usage: python scripts/validate_strategy_order_size.py "
            "[dataset.csv]",
            file=sys.stderr,
        )

        return 1

    path = (
        Path(sys.argv[1])
        if len(sys.argv) == 2
        else ORDER_SIZE_PATH
    )

    try:
        groups = validate_order_size_dataset(path)

        matches, observations = validate_pov_capacity(groups)

        print("RiskBook | Three-Strategy Order Size Validation")
        print()
        print(f"Dataset: {path}")
        print(f"Parent quantities: {len(EXPECTED_QUANTITIES)}")
        print(f"Seeds per quantity: {len(EXPECTED_SEEDS)}")
        print(f"Strategy observations: {EXPECTED_ROWS}")

        print(
            "Matched scenarios: "
            f"{len(EXPECTED_QUANTITIES) * len(EXPECTED_SEEDS)}"
        )

        print("Configuration validation: PASSED")
        print("Quantity conservation: PASSED")
        print("Execution count validation: PASSED")
        print("Financial metric reconstruction: PASSED")
        print("External participation accounting: PASSED")
        print("Matched arrival midpoints: PASSED")
        print("Cross-quantity arrival consistency: PASSED")
        print("Embedded baseline reproduction: PASSED")
        print("Previous order-size reconciliation: PASSED")
        print("POV cumulative capacity constraint: PASSED")

        print(
            f"POV executions reaching capacity: "
            f"{matches}/{observations}"
        )

        print_completion_summary(groups)

        print()
        print("All order-size validation checks passed.")

        return 0

    except (
        OSError,
        ValueError,
        KeyError,
        TypeError,
        ArithmeticError,
        csv.Error,
    ) as error:
        print(
            f"Validation failed: {error}",
            file=sys.stderr,
        )

        return 1


if __name__ == "__main__":
    sys.exit(main())