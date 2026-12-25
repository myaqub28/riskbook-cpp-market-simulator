import csv
import sys

from collections import defaultdict
from decimal import Decimal
from itertools import product
from pathlib import Path

from validate_strategy_experiments import (
    BPS_TOLERANCE,
    EXPECTED_COLUMNS,
    EXPECTED_SEEDS,
    EXPECTED_STRATEGIES,
    MONEY_TOLERANCE,
    RATE_TOLERANCE,
    check_close,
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

MARKET_ACTIVITY_PATH = (
    DATA_DIRECTORY / "strategy_market_activity.csv"
)

REFERENCE_PATH = (
    DATA_DIRECTORY / "market_activity_observations.csv"
)

BASELINE_PATH = DATA_DIRECTORY / "strategy_baseline.csv"

ARRIVAL_RATES = (
    10,
    25,
    50,
    100,
    200,
)

EXECUTION_DURATIONS = (
    15,
    30,
    60,
    120,
    240,
)

EXPECTED_CONFIGURATIONS = tuple(
    product(
        ARRIVAL_RATES,
        EXECUTION_DURATIONS,
    )
)

BASELINE_CONFIGURATION = (100, 120)

EXPECTED_SCENARIOS = (
    len(EXPECTED_CONFIGURATIONS)
    * len(EXPECTED_SEEDS)
)

EXPECTED_ROWS = (
    EXPECTED_SCENARIOS
    * len(EXPECTED_STRATEGIES)
)

REFERENCE_COLUMNS = [
    "arrival_rate",
    "execution_duration",
    "seed",
    "parent_quantity",
    "twap_slices",
    "warmup_seconds",
    "immediate_executed_quantity",
    "twap_executed_quantity",
    "immediate_fill_rate",
    "twap_fill_rate",
    "immediate_trade_count",
    "twap_trade_count",
    "arrival_midpoint",
    "immediate_average_price",
    "twap_average_price",
    "immediate_cost_dollars",
    "twap_cost_dollars",
    "immediate_cost_bps",
    "twap_cost_bps",
    "savings_dollars",
    "savings_bps",
    "both_fully_filled",
]

IMMEDIATE_INVARIANT_FIELDS = (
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
)


def read_csv(path, columns, expected_rows):
    with path.open(
        "r",
        encoding="utf-8",
        newline="",
    ) as file:
        reader = csv.DictReader(file)

        require(
            reader.fieldnames == columns,
            f"Unexpected CSV schema in {path.name}",
        )

        rows = list(reader)

    require(
        len(rows) == expected_rows,
        (
            f"Expected {expected_rows} rows in "
            f"{path.name}, received {len(rows)}"
        ),
    )

    for line_number, row in enumerate(rows, start=2):
        require(
            None not in row
            and None not in row.values(),
            (
                f"Malformed CSV row in "
                f"{path.name} at line {line_number}"
            ),
        )

    return rows


def read_market_activity_dataset(path):
    return read_csv(
        path,
        EXPECTED_COLUMNS,
        EXPECTED_ROWS,
    )


def validate_market_configuration(row):
    rate = int(row["arrival_rate"])

    duration = int(row["execution_seconds"])

    require(
        rate in ARRIVAL_RATES,
        f"Unexpected arrival rate {rate}",
    )

    require(
        duration in EXECUTION_DURATIONS,
        f"Unexpected execution duration {duration}",
    )

    baseline = dict(row)

    baseline["arrival_rate"] = "100"
    baseline["execution_seconds"] = "120"

    validate_configuration(baseline)


def validate_observations(rows):
    require(
        len(rows) == EXPECTED_ROWS,
        "Incorrect market activity observation count",
    )

    groups = defaultdict(lambda: defaultdict(dict))

    for line_number, row in enumerate(rows, start=2):
        try:
            rate = int(row["arrival_rate"])

            duration = int(row["execution_seconds"])

            seed = int(row["seed"])

            strategy = row["strategy"]

            configuration = (rate, duration)

            require(
                seed in EXPECTED_SEEDS,
                f"Unexpected seed {seed}",
            )

            require(
                strategy in EXPECTED_STRATEGIES,
                f"Unexpected strategy {strategy}",
            )

            require(
                strategy not in groups[configuration][seed],
                (
                    f"Duplicate observation at "
                    f"rate={rate}, duration={duration}, "
                    f"seed={seed}, strategy={strategy}"
                ),
            )

            validate_market_configuration(row)

            validate_quantities(row)

            validate_execution_counts(row)

            validate_financial_metrics(row)

            validate_participation(row)

            groups[configuration][seed][strategy] = row

        except (ValueError, KeyError, TypeError) as error:
            raise ValueError(
                f"CSV line {line_number}: {error}"
            ) from error

    return groups


def validate_matched_groups(groups):
    require(
        set(groups) == set(EXPECTED_CONFIGURATIONS),
        "Missing or unexpected market configurations",
    )

    for configuration, experiments in groups.items():
        require(
            set(experiments) == EXPECTED_SEEDS,
            f"Incorrect seed coverage at {configuration}",
        )

        for seed, strategies in experiments.items():
            require(
                set(strategies) == EXPECTED_STRATEGIES,
                (
                    f"Incomplete strategy group at "
                    f"{configuration}, seed={seed}"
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
                    f"{configuration}, seed={seed}"
                ),
            )


def validate_cross_duration_consistency(groups):
    for rate in ARRIVAL_RATES:
        for seed in sorted(EXPECTED_SEEDS):
            reference = groups[
                (rate, EXECUTION_DURATIONS[0])
            ][seed]["Immediate"]

            for duration in EXECUTION_DURATIONS[1:]:
                current = groups[
                    (rate, duration)
                ][seed]["Immediate"]

                for field in IMMEDIATE_INVARIANT_FIELDS:
                    require(
                        current[field] == reference[field],
                        (
                            f"Immediate execution changed "
                            f"across durations for "
                            f"rate={rate}, seed={seed}, "
                            f"duration={duration}, "
                            f"field={field}"
                        ),
                    )


def validate_embedded_baseline(groups, baseline_path):
    rows = read_dataset(baseline_path)

    validate_dataset(rows)

    for row in rows:
        seed = int(row["seed"])

        strategy = row["strategy"]

        embedded = groups[
            BASELINE_CONFIGURATION
        ][seed][strategy]

        require(
            embedded == row,
            (
                f"Embedded baseline mismatch for "
                f"seed={seed}, strategy={strategy}"
            ),
        )


def compare_optional_values(
    actual,
    expected,
    tolerance,
    field,
):
    if actual == "" or expected == "":
        require(
            actual == expected,
            f"Availability mismatch for {field}",
        )

        return

    check_close(
        decimal_value(actual, field),
        decimal_value(expected, field),
        tolerance,
        field,
    )


def validate_reference_strategy(
    current,
    reference,
    prefix,
):
    for field in (
        "executed_quantity",
        "trade_count",
    ):
        require(
            int(current[field])
            == int(reference[f"{prefix}_{field}"]),
            f"Historical {prefix} {field} mismatch",
        )

    fields = (
        (
            "fill_rate",
            "fill_rate",
            RATE_TOLERANCE,
        ),
        (
            "average_execution_price",
            "average_price",
            MONEY_TOLERANCE,
        ),
        (
            "execution_cost_dollars",
            "cost_dollars",
            MONEY_TOLERANCE,
        ),
        (
            "execution_cost_bps",
            "cost_bps",
            BPS_TOLERANCE,
        ),
    )

    for current_field, reference_field, tolerance in fields:
        compare_optional_values(
            current[current_field],
            reference[f"{prefix}_{reference_field}"],
            tolerance,
            f"Historical {prefix} {reference_field}",
        )


def validate_reference_savings(
    immediate,
    twap,
    reference,
):
    completed = (
        immediate["fully_executed"] == "1"
        and twap["fully_executed"] == "1"
    )

    require(
        reference["both_fully_filled"]
        == str(int(completed)),
        "Historical completion flag mismatch",
    )

    if not completed:
        require(
            reference["savings_dollars"] == ""
            and reference["savings_bps"] == "",
            "Historical savings present for incomplete pair",
        )

        return False

    fields = (
        (
            "execution_cost_dollars",
            "savings_dollars",
            MONEY_TOLERANCE,
        ),
        (
            "execution_cost_bps",
            "savings_bps",
            BPS_TOLERANCE,
        ),
    )

    for cost_field, savings_field, tolerance in fields:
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

        check_close(
            savings,
            decimal_value(
                reference[savings_field],
                savings_field,
            ),
            tolerance,
            f"Historical {savings_field}",
        )

    return True


def validate_reference_dataset(groups, reference_path):
    rows = read_csv(
        reference_path,
        REFERENCE_COLUMNS,
        EXPECTED_SCENARIOS,
    )

    expected = {
        (rate, duration, seed)
        for rate, duration in EXPECTED_CONFIGURATIONS
        for seed in EXPECTED_SEEDS
    }

    observed = set()

    comparable = 0

    for line_number, row in enumerate(rows, start=2):
        try:
            rate = int(row["arrival_rate"])

            duration = int(row["execution_duration"])

            seed = int(row["seed"])

            key = (rate, duration, seed)

            require(
                key in expected,
                f"Unexpected historical scenario {key}",
            )

            require(
                key not in observed,
                f"Duplicate historical scenario {key}",
            )

            observed.add(key)

            strategies = groups[(rate, duration)][seed]

            immediate = strategies["Immediate"]
            twap = strategies["TWAP"]

            require(
                int(row["parent_quantity"]) == 10000,
                "Historical parent quantity mismatch",
            )

            require(
                int(row["twap_slices"]) == 12,
                "Historical TWAP slice mismatch",
            )

            require(
                decimal_value(
                    row["warmup_seconds"],
                    "warmup_seconds",
                )
                == Decimal("60"),
                "Historical warm-up mismatch",
            )

            compare_optional_values(
                immediate["arrival_midpoint"],
                row["arrival_midpoint"],
                MONEY_TOLERANCE,
                "Historical arrival midpoint",
            )

            validate_reference_strategy(
                immediate,
                row,
                "immediate",
            )

            validate_reference_strategy(
                twap,
                row,
                "twap",
            )

            comparable += int(
                validate_reference_savings(
                    immediate,
                    twap,
                    row,
                )
            )

        except (ValueError, KeyError, TypeError) as error:
            raise ValueError(
                f"Reference CSV line {line_number}: {error}"
            ) from error

    require(
        observed == expected,
        "Missing historical scenarios",
    )

    return len(observed), comparable


def pov_capacity_diagnostics(groups):
    observations = 0
    capacity_matches = 0
    mismatches = 0

    for configuration in EXPECTED_CONFIGURATIONS:
        for seed in sorted(EXPECTED_SEEDS):
            row = groups[configuration][seed]["POV"]

            quantity = int(row["parent_quantity"])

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
                    f"{configuration}, seed={seed}"
                ),
            )

            observations += 1

            capacity_matches += int(
                executed == capacity
            )

            predicted = capacity == quantity

            completed = (
                row["fully_executed"] == "1"
            )

            mismatches += int(
                predicted != completed
            )

    return {
        "observations": observations,
        "capacity_matches": capacity_matches,
        "completion_mismatches": mismatches,
    }


def print_completion_summary(groups):
    print()

    print(
        f"{'Rate':>7}"
        f"{'Time':>7}"
        f"{'Immediate':>13}"
        f"{'TWAP':>10}"
        f"{'POV':>10}"
        f"{'Triples':>10}"
    )

    print("-" * 57)

    totals = {
        strategy: 0
        for strategy in EXPECTED_STRATEGIES
    }

    total_triples = 0

    for rate, duration in EXPECTED_CONFIGURATIONS:
        experiments = groups[(rate, duration)]

        counts = {
            strategy: sum(
                int(rows[strategy]["fully_executed"])
                for rows in experiments.values()
            )
            for strategy in EXPECTED_STRATEGIES
        }

        triples = sum(
            all(
                row["fully_executed"] == "1"
                for row in rows.values()
            )
            for rows in experiments.values()
        )

        for strategy in EXPECTED_STRATEGIES:
            totals[strategy] += counts[strategy]

        total_triples += triples

        print(
            f"{rate:>7}"
            f"{duration:>7}"
            f"{counts['Immediate']:>13}"
            f"{counts['TWAP']:>10}"
            f"{counts['POV']:>10}"
            f"{triples:>10}"
        )

    print()
    print("=== Overall Completion ===")

    for strategy in ("Immediate", "TWAP", "POV"):
        completed = totals[strategy]

        print(
            f"{strategy}: "
            f"{completed}/{EXPECTED_SCENARIOS} "
            f"({completed / EXPECTED_SCENARIOS:.2%})"
        )

    print()
    print(f"Fully completed triples: {total_triples}")


def validate_market_activity_dataset(
    path=MARKET_ACTIVITY_PATH,
    baseline_path=BASELINE_PATH,
    reference_path=REFERENCE_PATH,
):
    rows = read_market_activity_dataset(path)

    groups = validate_observations(rows)

    validate_matched_groups(groups)

    validate_cross_duration_consistency(groups)

    validate_embedded_baseline(
        groups,
        baseline_path,
    )

    validate_reference_dataset(
        groups,
        reference_path,
    )

    pov_capacity_diagnostics(groups)

    return groups


def main():
    if len(sys.argv) > 2:
        print(
            "Usage: python scripts/"
            "validate_strategy_market_activity.py "
            "[dataset.csv]",
            file=sys.stderr,
        )

        return 1

    path = (
        Path(sys.argv[1])
        if len(sys.argv) == 2
        else MARKET_ACTIVITY_PATH
    )

    try:
        groups = validate_market_activity_dataset(path)

        diagnostics = pov_capacity_diagnostics(groups)

        print(
            "RiskBook | Three-Strategy "
            "Market Activity Validation"
        )

        print()

        print(f"Dataset: {path}")

        print(f"Arrival rates: {len(ARRIVAL_RATES)}")

        print(
            f"Execution durations: "
            f"{len(EXECUTION_DURATIONS)}"
        )

        print(
            f"Configurations: "
            f"{len(EXPECTED_CONFIGURATIONS)}"
        )

        print(f"Matched scenarios: {EXPECTED_SCENARIOS}")

        print(f"Strategy observations: {EXPECTED_ROWS}")

        print()

        print("Dataset structure: PASSED")
        print("Configuration validation: PASSED")
        print("Quantity conservation: PASSED")
        print("Execution count validation: PASSED")
        print("Financial calculations: PASSED")
        print("Participation accounting: PASSED")
        print("Matched arrival midpoints: PASSED")
        print("Cross-duration Immediate consistency: PASSED")
        print("Embedded baseline reproduction: PASSED")
        print("Historical market activity reconciliation: PASSED")
        print("POV capacity constraint: PASSED")

        print()

        print(
            "POV executions reaching capacity: "
            f"{diagnostics['capacity_matches']}/"
            f"{diagnostics['observations']}"
        )

        print(
            "Volume prediction mismatches: "
            f"{diagnostics['completion_mismatches']}/"
            f"{diagnostics['observations']}"
        )

        print_completion_summary(groups)

        print()
        print("All market activity validation checks passed.")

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