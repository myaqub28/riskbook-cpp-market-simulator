"""Validate fine-grained POV participation boundary experiments."""

import csv
import sys

from pathlib import Path

from validate_strategy_experiments import (
    EXPECTED_SEEDS,
    EXPECTED_STRATEGIES,
    require,
)

from validate_strategy_participation import (
    read_participation_dataset,
    validate_control_strategies,
    validate_matched_groups,
    validate_observations,
    validate_participation_dataset,
)


BOUNDARY_RATES = tuple(range(600, 751, 10))

OVERLAPPING_RATES = (600, 650, 750)

REFERENCE_RATE = 650

EXPECTED_ROWS = (
    len(BOUNDARY_RATES)
    * len(EXPECTED_SEEDS)
    * len(EXPECTED_STRATEGIES)
)


def required_external_volume(quantity, rate):
    require(quantity > 0, "Invalid parent quantity")
    require(0 < rate <= 10000, "Invalid participation rate")

    return (quantity * 10000 + rate - 1) // rate


def validate_overlapping_configurations(
    boundary_groups,
    participation_groups,
):
    checked = 0

    for rate in OVERLAPPING_RATES:
        for seed in sorted(EXPECTED_SEEDS):
            for strategy in sorted(EXPECTED_STRATEGIES):
                boundary = boundary_groups[rate][seed][strategy]

                original = (
                    participation_groups[rate][seed][strategy]
                )

                require(
                    boundary == original,
                    (
                        f"Overlapping observation mismatch at "
                        f"rate={rate}, seed={seed}, "
                        f"strategy={strategy}"
                    ),
                )

                checked += 1

    return checked


def validate_volume_constraints(groups):
    for rate, experiments in groups.items():
        for seed, strategies in experiments.items():
            row = strategies["POV"]

            quantity = int(row["parent_quantity"])
            executed = int(row["executed_quantity"])
            volume = int(row["external_traded_volume"])

            require(
                volume >= 0,
                f"Negative external volume at seed={seed}",
            )

            permitted_quantity = min(
                quantity,
                volume * rate // 10000,
            )

            require(
                executed <= permitted_quantity,
                (
                    f"POV participation constraint exceeded at "
                    f"rate={rate}, seed={seed}"
                ),
            )

            required = required_external_volume(
                quantity,
                rate,
            )

            if row["fully_executed"] == "1":
                require(
                    volume >= required,
                    (
                        f"Completion below required volume at "
                        f"rate={rate}, seed={seed}"
                    ),
                )


def volume_diagnostics(rate, experiments):
    rows = [
        experiments[seed]["POV"]
        for seed in sorted(experiments)
    ]

    quantity = int(rows[0]["parent_quantity"])

    required = required_external_volume(
        quantity,
        rate,
    )

    predicted = 0
    actual = 0
    mismatches = 0

    for row in rows:
        volume = int(row["external_traded_volume"])

        sufficient_volume = volume >= required
        completed = row["fully_executed"] == "1"

        predicted += int(sufficient_volume)
        actual += int(completed)

        mismatches += int(
            sufficient_volume != completed
        )

    return {
        "required_external_volume": required,
        "volume_predicted_completions": predicted,
        "observed_completions": actual,
        "volume_prediction_mismatches": mismatches,
        "volume_prediction_accuracy": (
            1.0 - mismatches / len(rows)
        ),
    }


def validate_boundary_dataset(
    boundary_path,
    participation_path,
    baseline_path,
):
    participation_groups = validate_participation_dataset(
        participation_path,
        baseline_path,
    )

    rows = read_participation_dataset(
        boundary_path,
        EXPECTED_ROWS,
    )

    groups = validate_observations(
        rows,
        BOUNDARY_RATES,
    )

    validate_matched_groups(
        groups,
        BOUNDARY_RATES,
    )

    validate_control_strategies(
        groups,
        REFERENCE_RATE,
    )

    validate_overlapping_configurations(
        groups,
        participation_groups,
    )

    validate_volume_constraints(groups)

    return groups


def print_boundary_summary(groups):
    total_completed = 0
    total_mismatches = 0

    print()
    print(
        f"{'Target':>9}"
        f"{'Required':>13}"
        f"{'Predicted':>13}"
        f"{'Observed':>12}"
        f"{'Mismatches':>14}"
    )

    print("-" * 61)

    for rate in BOUNDARY_RATES:
        diagnostics = volume_diagnostics(
            rate,
            groups[rate],
        )

        required = diagnostics["required_external_volume"]

        predicted = diagnostics[
            "volume_predicted_completions"
        ]

        observed = diagnostics["observed_completions"]

        mismatches = diagnostics[
            "volume_prediction_mismatches"
        ]

        total_completed += observed
        total_mismatches += mismatches

        print(
            f"{rate / 100:>8.1f}%"
            f"{required:>13,}"
            f"{predicted:>13}"
            f"{observed:>12}"
            f"{mismatches:>14}"
        )

    print()
    print(f"Fully completed POV orders: {total_completed}")
    print(f"Volume prediction mismatches: {total_mismatches}")


def main():
    if len(sys.argv) != 4:
        print(
            "Usage: python3 validate_participation_boundary.py "
            "<boundary.csv> <participation.csv> <baseline.csv>",
            file=sys.stderr,
        )
        return 1

    try:
        groups = validate_boundary_dataset(
            Path(sys.argv[1]),
            Path(sys.argv[2]),
            Path(sys.argv[3]),
        )

        overlap_count = (
            len(OVERLAPPING_RATES)
            * len(EXPECTED_SEEDS)
            * len(EXPECTED_STRATEGIES)
        )

        print("RiskBook | Participation Boundary Validation")
        print()
        print(f"Validated observations: {EXPECTED_ROWS}")
        print(f"Configurations: {len(groups)}")
        print(f"Seeds per configuration: {len(EXPECTED_SEEDS)}")
        print(f"Overlapping observations: {overlap_count}")

        print_boundary_summary(groups)

        print()
        print("Dataset structure: PASSED")
        print("Configuration validation: PASSED")
        print("Quantity conservation: PASSED")
        print("Execution counts: PASSED")
        print("Financial calculations: PASSED")
        print("Participation constraints: PASSED")
        print("Matched experiment validation: PASSED")
        print("Control strategy invariance: PASSED")
        print("Overlapping configurations: PASSED")
        print("External volume constraints: PASSED")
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