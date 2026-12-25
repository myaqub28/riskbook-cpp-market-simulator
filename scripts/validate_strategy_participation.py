"""Validate RiskBook participation sensitivity experiments."""

import csv
import sys

from collections import defaultdict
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


EXPECTED_RATES = (
    100,
    250,
    500,
    600,
    650,
    750,
    1000,
    1500,
    2500,
)

BASELINE_RATE = 1000

EXPECTED_ROWS = (
    len(EXPECTED_RATES)
    * len(EXPECTED_SEEDS)
    * len(EXPECTED_STRATEGIES)
)


def read_participation_dataset(
    path,
    expected_rows=EXPECTED_ROWS,
):
    with path.open(
        "r",
        encoding="utf-8",
        newline="",
    ) as file:
        reader = csv.DictReader(file)

        require(
            reader.fieldnames == EXPECTED_COLUMNS,
            "Unexpected participation CSV schema",
        )

        rows = list(reader)

    require(
        len(rows) == expected_rows,
        (
            f"Expected {expected_rows} observations, "
            f"received {len(rows)}"
        ),
    )

    return rows


def validate_experiment_configuration(
    row,
    expected_rates=EXPECTED_RATES,
):
    rate = int(row["participation_bps"])

    require(
        rate in expected_rates,
        f"Unexpected participation target {rate}",
    )

    baseline_configuration = dict(row)

    baseline_configuration["participation_bps"] = str(
        BASELINE_RATE
    )

    validate_configuration(baseline_configuration)


def validate_observations(
    rows,
    expected_rates=EXPECTED_RATES,
):
    groups = defaultdict(lambda: defaultdict(dict))

    for line_number, row in enumerate(rows, start=2):
        try:
            require(
                None not in row and None not in row.values(),
                "Incorrect number of CSV fields",
            )

            rate = int(row["participation_bps"])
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
                strategy not in groups[rate][seed],
                (
                    f"Duplicate observation for rate={rate}, "
                    f"seed={seed}, strategy={strategy}"
                ),
            )

            validate_experiment_configuration(
                row,
                expected_rates,
            )
            validate_quantities(row)
            validate_execution_counts(row)
            validate_financial_metrics(row)
            validate_participation(row)

            groups[rate][seed][strategy] = row

        except ValueError as error:
            raise ValueError(
                f"CSV line {line_number}: {error}"
            ) from error

    return groups


def validate_matched_groups(
    groups,
    expected_rates=EXPECTED_RATES,
):
    require(
        set(groups) == set(expected_rates),
        "Missing or unexpected participation configurations",
    )

    for rate, experiments in groups.items():
        require(
            set(experiments) == EXPECTED_SEEDS,
            f"Unexpected seed coverage at rate {rate}",
        )

        for seed, strategies in experiments.items():
            require(
                set(strategies) == EXPECTED_STRATEGIES,
                (
                    f"Incomplete strategy group at "
                    f"rate={rate}, seed={seed}"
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
                    f"rate={rate}, seed={seed}"
                ),
            )


def validate_control_strategies(
    groups,
    reference_rate=BASELINE_RATE,
):
    baseline = groups[reference_rate]

    for rate, experiments in groups.items():
        for seed, strategies in experiments.items():
            for strategy in ("Immediate", "TWAP"):
                reference = baseline[seed][strategy]
                current = strategies[strategy]

                for field in EXPECTED_COLUMNS:
                    if field == "participation_bps":
                        continue

                    require(
                        current[field] == reference[field],
                        (
                            f"Control strategy changed at "
                            f"rate={rate}, seed={seed}, "
                            f"strategy={strategy}, "
                            f"field={field}"
                        ),
                    )


def validate_embedded_baseline(groups, baseline_path):
    baseline_rows = read_dataset(baseline_path)

    validate_dataset(baseline_rows)

    for row in baseline_rows:
        seed = int(row["seed"])
        strategy = row["strategy"]

        embedded = groups[BASELINE_RATE][seed][strategy]

        require(
            embedded == row,
            (
                f"Embedded baseline mismatch for "
                f"seed={seed}, strategy={strategy}"
            ),
        )


def print_completion_summary(groups):
    total_completed = 0

    print()
    print(
        f"{'Target':>10}"
        f"{'Scenarios':>12}"
        f"{'POV complete':>16}"
        f"{'All complete':>16}"
    )

    print("-" * 54)

    for rate in EXPECTED_RATES:
        experiments = groups[rate]

        pov_completed = sum(
            group["POV"]["fully_executed"] == "1"
            for group in experiments.values()
        )

        all_completed = sum(
            all(
                row["fully_executed"] == "1"
                for row in group.values()
            )
            for group in experiments.values()
        )

        total_completed += all_completed

        print(
            f"{rate / 100:>9.1f}%"
            f"{len(experiments):>12}"
            f"{pov_completed:>16}"
            f"{all_completed:>16}"
        )

    return total_completed


def validate_participation_dataset(
    dataset_path,
    baseline_path,
):
    rows = read_participation_dataset(dataset_path)

    groups = validate_observations(rows)

    validate_matched_groups(groups)

    validate_control_strategies(groups)

    validate_embedded_baseline(
        groups,
        baseline_path,
    )

    return groups


def main():
    if len(sys.argv) != 3:
        print(
            "Usage: python3 validate_strategy_participation.py "
            "<participation.csv> <baseline.csv>",
            file=sys.stderr,
        )
        return 1

    dataset_path = Path(sys.argv[1])
    baseline_path = Path(sys.argv[2])

    try:
        groups = validate_participation_dataset(
            dataset_path,
            baseline_path,
        )

        print(
            "RiskBook | Participation Sensitivity Validation"
        )

        print()
        print(f"Validated observations: {EXPECTED_ROWS}")
        print(f"Configurations: {len(groups)}")
        print(f"Seeds per configuration: {len(EXPECTED_SEEDS)}")
        print(
            f"Matched experiments: "
            f"{len(groups) * len(EXPECTED_SEEDS)}"
        )

        completed = print_completion_summary(groups)

        print()
        print(f"Fully completed triples: {completed}")
        print()
        print("Dataset structure: PASSED")
        print("Configuration validation: PASSED")
        print("Quantity conservation: PASSED")
        print("Execution count validation: PASSED")
        print("Financial calculations: PASSED")
        print("Participation constraints: PASSED")
        print("Matched experiment validation: PASSED")
        print("Control strategy invariance: PASSED")
        print("Embedded baseline equivalence: PASSED")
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