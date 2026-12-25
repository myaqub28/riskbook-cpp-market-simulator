"""Analyze fine-grained POV participation boundary experiments."""

import csv
import statistics
import sys

from pathlib import Path

from analyze_strategy_participation import (
    COMPARISONS,
    collect_pairs,
    print_summary,
    summarize_pairs,
    summarize_participation,
    write_csv,
)

from validate_participation_boundary import (
    BOUNDARY_RATES,
    validate_boundary_dataset,
    volume_diagnostics,
)


COMPLETION_THRESHOLDS = (
    0.50,
    0.90,
    0.95,
    0.99,
    1.00,
)


def summarize_boundary(rate, experiments):
    summary = summarize_participation(
        rate,
        experiments,
    )

    diagnostics = volume_diagnostics(
        rate,
        experiments,
    )

    rows = [
        experiments[seed]["POV"]
        for seed in sorted(experiments)
    ]

    volumes = [
        int(row["external_traded_volume"])
        for row in rows
    ]

    quantity = int(rows[0]["parent_quantity"])

    mean_volume = statistics.mean(volumes)

    if mean_volume <= 0:
        raise ValueError(
            f"Invalid mean external volume at rate {rate}"
        )

    summary.update(diagnostics)

    summary.update({
        "minimum_external_volume": min(volumes),
        "maximum_external_volume": max(volumes),
        "median_external_volume": statistics.median(
            volumes
        ),
        "external_volume_std_dev": statistics.stdev(
            volumes
        ),
        "participation_at_mean_volume": (
            quantity / mean_volume
        ),
        "volume_predicted_completion_rate": (
            diagnostics["volume_predicted_completions"]
            / len(rows)
        ),
    })

    return summary


def calculate_thresholds(summaries):
    thresholds = []

    ordered = sorted(
        summaries,
        key=lambda row: row["participation_bps"],
    )

    for threshold in COMPLETION_THRESHOLDS:
        qualifying = [
            row
            for row in ordered
            if row["completion_rate"] >= threshold
        ]

        selected = qualifying[0] if qualifying else None

        thresholds.append({
            "required_completion_rate": threshold,
            "minimum_tested_participation_bps": (
                selected["participation_bps"]
                if selected else None
            ),
            "minimum_tested_participation_rate": (
                selected["target_participation"]
                if selected else None
            ),
            "observed_completion_rate": (
                selected["completion_rate"]
                if selected else None
            ),
            "completion_wilson_lower": (
                selected["completion_wilson_lower"]
                if selected else None
            ),
            "completion_wilson_upper": (
                selected["completion_wilson_upper"]
                if selected else None
            ),
            "mean_fill_rate": (
                selected["mean_fill_rate"]
                if selected else None
            ),
            "mean_child_orders": (
                selected["mean_child_orders"]
                if selected else None
            ),
        })

    return thresholds


def print_volume_summary(summary):
    required = summary["required_external_volume"]

    predicted = summary[
        "volume_predicted_completions"
    ]

    actual = summary["observed_completions"]

    mismatches = summary[
        "volume_prediction_mismatches"
    ]

    implied_rate = summary[
        "participation_at_mean_volume"
    ]

    print(
        f"Required external volume: {required:,}"
    )

    print(
        f"Mean external volume: "
        f"{summary['mean_external_volume']:,.2f}"
    )

    print(
        f"External volume standard deviation: "
        f"{summary['external_volume_std_dev']:,.2f}"
    )

    print(
        f"Participation at mean volume: "
        f"{implied_rate:.6%}"
    )

    print(f"Volume-predicted completions: {predicted}")
    print(f"Observed completions: {actual}")
    print(f"Volume prediction mismatches: {mismatches}")


def print_thresholds(thresholds):
    print()
    print("=== Observed Completion Thresholds ===")
    print()

    print(
        f"{'Required':>12}"
        f"{'Min target':>14}"
        f"{'Observed':>13}"
        f"{'Wilson lower':>16}"
        f"{'Wilson upper':>16}"
    )

    print("-" * 71)

    for row in thresholds:
        required = row["required_completion_rate"]

        target = row[
            "minimum_tested_participation_rate"
        ]

        if target is None:
            print(
                f"{required:>12.0%}"
                f"{'N/A':>14}"
            )
            continue

        observed = row["observed_completion_rate"]
        lower = row["completion_wilson_lower"]
        upper = row["completion_wilson_upper"]

        print(
            f"{required:>12.0%}"
            f"{target:>14.1%}"
            f"{observed:>13.2%}"
            f"{lower:>16.2%}"
            f"{upper:>16.2%}"
        )


def analyze_boundary(groups):
    summaries = []
    comparisons = []
    all_pairs = []

    for rate in BOUNDARY_RATES:
        experiments = groups[rate]

        summary = summarize_boundary(
            rate,
            experiments,
        )

        summaries.append(summary)

        for first, second in COMPARISONS:
            pairs = collect_pairs(
                rate,
                experiments,
                first,
                second,
            )

            result = summarize_pairs(
                rate,
                first,
                second,
                pairs,
            )

            comparisons.append(result)
            all_pairs.extend(pairs)

            if first == "TWAP" and second == "POV":
                print_summary(summary, result)
                print_volume_summary(summary)

    thresholds = calculate_thresholds(summaries)

    return (
        summaries,
        comparisons,
        all_pairs,
        thresholds,
    )


def main():
    if len(sys.argv) != 5:
        print(
            "Usage: python3 analyze_participation_boundary.py "
            "<boundary.csv> <participation.csv> "
            "<baseline.csv> <output_directory>",
            file=sys.stderr,
        )
        return 1

    boundary_path = Path(sys.argv[1])
    participation_path = Path(sys.argv[2])
    baseline_path = Path(sys.argv[3])
    output_directory = Path(sys.argv[4])

    try:
        groups = validate_boundary_dataset(
            boundary_path,
            participation_path,
            baseline_path,
        )

        output_directory.mkdir(
            parents=True,
            exist_ok=True,
        )

        print("RiskBook | POV Participation Boundary Analysis")

        (
            summaries,
            comparisons,
            all_pairs,
            thresholds,
        ) = analyze_boundary(groups)

        write_csv(
            output_directory / "boundary_summary.csv",
            summaries,
        )

        write_csv(
            output_directory / "boundary_pairwise.csv",
            comparisons,
        )

        write_csv(
            output_directory / "boundary_savings.csv",
            all_pairs,
        )

        write_csv(
            output_directory / "boundary_thresholds.csv",
            thresholds,
        )

        print_thresholds(thresholds)

        total_observations = sum(
            row["observations"]
            for row in summaries
        )

        total_completed = sum(
            row["completed_orders"]
            for row in summaries
        )

        total_mismatches = sum(
            row["volume_prediction_mismatches"]
            for row in summaries
        )

        accuracy = (
            1.0 - total_mismatches / total_observations
        )

        print()
        print("=== Boundary Analysis Summary ===")
        print(f"Participation configurations: {len(summaries)}")
        print(f"POV observations: {total_observations}")
        print(f"Completed POV orders: {total_completed}")
        print(f"Pairwise summaries: {len(comparisons)}")
        print(f"Individual savings observations: {len(all_pairs)}")
        print(f"Completion thresholds: {len(thresholds)}")
        print(f"Volume prediction mismatches: {total_mismatches}")
        print(f"Volume classification accuracy: {accuracy:.4%}")
        print()
        print("Statistical analysis completed.")
        print(f"Output directory: {output_directory}")

        return 0

    except (OSError, ValueError, csv.Error) as error:
        print(
            f"Analysis failed: {error}",
            file=sys.stderr,
        )
        return 1


if __name__ == "__main__":
    raise SystemExit(main())