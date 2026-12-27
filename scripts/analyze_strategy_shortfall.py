"""Statistical analysis of RiskBook implementation shortfall."""

import argparse
import csv
import math
import statistics
import sys

from collections import defaultdict
from pathlib import Path

import numpy as np

from analyze_strategy_participation import (
    student_interval,
    wilson_interval,
)

from validate_strategy_shortfall import (
    DEFAULT_DIRECTORY,
    DEFAULT_REFERENCE_DIRECTORY,
    EXPECTED_COLUMNS,
    EXPECTED_ROWS,
    STRATEGIES,
    ValidationError,
    expected_configurations,
    read_dataset,
    validate_dataset,
)


DEFAULT_OUTPUT_DIRECTORY = (
    DEFAULT_DIRECTORY.parent
    / "shortfall-analysis"
)

EXPERIMENTS_PER_CONFIGURATION = 100

BPS_SCALE = 10000.0

STUDY_NAMES = {
    "strategy_baseline.csv": "baseline",
    "strategy_participation.csv": "participation",
    "strategy_participation_boundary.csv": "boundary",
    "strategy_order_size.csv": "order_size",
    "strategy_market_activity.csv": "market_activity",
}

def optional_float(row, field):
    raw = row[field]

    if raw == "":
        return None

    value = float(raw)

    if not math.isfinite(value):
        raise ValueError(
            f"Non-finite value in {field}"
        )

    return value


def mean_or_none(values):
    if not values:
        return None

    return statistics.fmean(values)


def percentile(values, probability):
    if not values:
        return None

    return float(
        np.percentile(
            values,
            probability,
            method="linear",
        )
    )


def summarize_distribution(values, prefix):
    values = list(values)

    if any(
        not math.isfinite(value)
        for value in values
    ):
        raise ValueError(
            f"Non-finite observations in {prefix}"
        )

    count = len(values)

    lower, upper = student_interval(values)

    standard_deviation = (
        statistics.stdev(values)
        if count >= 2
        else None
    )

    standard_error = (
        standard_deviation / math.sqrt(count)
        if standard_deviation is not None
        else None
    )

    return {
        f"{prefix}_count": count,
        f"{prefix}_mean": mean_or_none(values),
        f"{prefix}_median": (
            statistics.median(values)
            if values
            else None
        ),
        f"{prefix}_std": standard_deviation,
        f"{prefix}_standard_error": standard_error,
        f"{prefix}_minimum": (
            min(values) if values else None
        ),
        f"{prefix}_p05": percentile(values, 5),
        f"{prefix}_p25": percentile(values, 25),
        f"{prefix}_p75": percentile(values, 75),
        f"{prefix}_p95": percentile(values, 95),
        f"{prefix}_maximum": (
            max(values) if values else None
        ),
        f"{prefix}_student_95_lower": lower,
        f"{prefix}_student_95_upper": upper,
    }

def calculate_execution_contribution(row):
    requested = int(row["parent_quantity"])

    executed = int(row["executed_quantity"])

    arrival = optional_float(
        row,
        "arrival_midpoint",
    )

    execution_cost = optional_float(
        row,
        "execution_cost_dollars",
    )

    if arrival is None:
        return None

    if arrival <= 0 or requested <= 0:
        raise ValueError(
            "Invalid parent benchmark notional"
        )

    if executed == 0:
        return 0.0

    if execution_cost is None:
        raise ValueError(
            "Executed order is missing execution cost"
        )

    return (
        execution_cost
        / (requested * arrival)
        * BPS_SCALE
    )


def financial_components(row):
    shortfall = optional_float(
        row,
        "implementation_shortfall_bps",
    )

    if shortfall is None:
        return None

    execution = calculate_execution_contribution(
        row
    )

    opportunity = optional_float(
        row,
        "opportunity_cost_bps",
    )

    if execution is None or opportunity is None:
        raise ValueError(
            "Available shortfall requires both cost components"
        )

    if not math.isclose(
        shortfall,
        execution + opportunity,
        rel_tol=1e-10,
        abs_tol=1e-8,
    ):
        raise ValueError(
            "Implementation shortfall decomposition failed"
        )

    return execution, opportunity, shortfall

def configuration_key(row):
    return (
        int(row["parent_quantity"]),
        float(row["execution_seconds"]),
        float(row["arrival_rate"]),
        int(row["participation_bps"]),
    )


def configuration_metadata(study, configuration):
    quantity, duration, arrival_rate, participation = (
        configuration
    )

    return {
        "study": study,
        "parent_quantity": quantity,
        "execution_seconds": duration,
        "arrival_rate": arrival_rate,
        "participation_bps": participation,
        "expected_events": arrival_rate * duration,
    }


def group_observations(rows):
    groups = defaultdict(
        lambda: defaultdict(dict)
    )

    for row in rows:
        configuration = configuration_key(row)

        seed = int(row["seed"])

        strategy = row["strategy"]

        if strategy not in STRATEGIES:
            raise ValueError(
                f"Unknown strategy: {strategy}"
            )

        experiment = groups[configuration][seed]

        if strategy in experiment:
            raise ValueError(
                "Duplicate strategy observation"
            )

        experiment[strategy] = row

    expected_seeds = set(
        range(1, EXPERIMENTS_PER_CONFIGURATION + 1)
    )

    for configuration, experiments in groups.items():
        if set(experiments) != expected_seeds:
            raise ValueError(
                f"Incomplete seed coverage: {configuration}"
            )

        for seed, experiment in experiments.items():
            if set(experiment) != set(STRATEGIES):
                raise ValueError(
                    f"Incomplete strategy coverage: "
                    f"{configuration}, seed {seed}"
                )

    return groups

def summarize_strategy(
    study,
    configuration,
    experiments,
    strategy,
):
    rows = [
        experiments[seed][strategy]
        for seed in sorted(experiments)
    ]

    count = len(rows)

    if count != EXPERIMENTS_PER_CONFIGURATION:
        raise ValueError(
            "Unexpected strategy observation count"
        )

    completed_count = sum(
        int(row["unfilled_quantity"]) == 0
        for row in rows
    )

    completely_unfilled_count = sum(
        int(row["executed_quantity"]) == 0
        for row in rows
    )

    partial_count = (
        count
        - completed_count
        - completely_unfilled_count
    )

    completion_lower, completion_upper = (
        wilson_interval(
            completed_count,
            count,
        )
    )

    fill_rates = [
        float(row["fill_rate"])
        for row in rows
    ]

    unfilled_quantities = [
        int(row["unfilled_quantity"])
        for row in rows
    ]

    shortfalls = []
    shortfall_dollars = []

    execution_contributions = []
    opportunity_contributions = []

    completed_shortfalls = []
    incomplete_shortfalls = []

    incomplete_opportunities = []

    missing_terminal = 0

    for row in rows:
        if row["terminal_midpoint"] == "":
            missing_terminal += 1

        components = financial_components(row)

        if components is None:
            continue

        execution, opportunity, shortfall = components

        dollars = optional_float(
            row,
            "implementation_shortfall_dollars",
        )

        if dollars is None:
            raise ValueError(
                "Shortfall dollars unexpectedly unavailable"
            )

        shortfalls.append(shortfall)
        shortfall_dollars.append(dollars)

        execution_contributions.append(
            execution
        )

        opportunity_contributions.append(
            opportunity
        )

        if int(row["unfilled_quantity"]) == 0:
            completed_shortfalls.append(
                shortfall
            )
        else:
            incomplete_shortfalls.append(
                shortfall
            )

            incomplete_opportunities.append(
                opportunity
            )

    available_count = len(shortfalls)

    missing_count = count - available_count

    coverage_lower, coverage_upper = (
        wilson_interval(
            available_count,
            count,
        )
    )

    result = configuration_metadata(
        study,
        configuration,
    )

    result.update({
        "strategy": strategy,
        "observations": count,
        "completed_count": completed_count,
        "partial_count": partial_count,
        "completely_unfilled_count": (
            completely_unfilled_count
        ),
        "completion_probability": (
            completed_count / count
        ),
        "completion_wilson_95_lower": completion_lower,
        "completion_wilson_95_upper": completion_upper,
        "mean_fill_rate": statistics.fmean(fill_rates),
        "mean_unfilled_quantity": statistics.fmean(
            unfilled_quantities
        ),
        "missing_terminal_count": missing_terminal,
        "available_shortfall_count": available_count,
        "missing_shortfall_count": missing_count,
        "shortfall_coverage": available_count / count,
        "coverage_wilson_95_lower": coverage_lower,
        "coverage_wilson_95_upper": coverage_upper,
        "positive_shortfall_count": sum(
            value > 0 for value in shortfalls
        ),
        "negative_shortfall_count": sum(
            value < 0 for value in shortfalls
        ),
        "zero_shortfall_count": sum(
            value == 0 for value in shortfalls
        ),
        "positive_opportunity_count": sum(
            value > 0
            for value in opportunity_contributions
        ),
        "negative_opportunity_count": sum(
            value < 0
            for value in opportunity_contributions
        ),
        "zero_opportunity_count": sum(
            value == 0
            for value in opportunity_contributions
        ),
    })

    distributions = {
        "shortfall_bps": shortfalls,
        "shortfall_dollars": shortfall_dollars,
        "execution_contribution_bps": (
            execution_contributions
        ),
        "opportunity_contribution_bps": (
            opportunity_contributions
        ),
        "completed_shortfall_bps": (
            completed_shortfalls
        ),
        "incomplete_shortfall_bps": (
            incomplete_shortfalls
        ),
        "incomplete_opportunity_bps": (
            incomplete_opportunities
        ),
    }

    for prefix, values in distributions.items():
        result.update(
            summarize_distribution(
                values,
                prefix,
            )
        )

    return result

def validate_strategy_summary(summary):
    count = summary["observations"]

    completed = summary["completed_count"]
    partial = summary["partial_count"]

    unfilled = summary[
        "completely_unfilled_count"
    ]

    available = summary[
        "available_shortfall_count"
    ]

    missing = summary[
        "missing_shortfall_count"
    ]

    if completed + partial + unfilled != count:
        raise ValueError(
            "Execution outcome counts do not reconcile"
        )

    if available + missing != count:
        raise ValueError(
            "Shortfall availability counts do not reconcile"
        )

    if not 0 <= summary["mean_fill_rate"] <= 1:
        raise ValueError(
            "Invalid mean fill rate"
        )

    if not 0 <= summary["completion_probability"] <= 1:
        raise ValueError(
            "Invalid completion probability"
        )

    if not 0 <= summary["shortfall_coverage"] <= 1:
        raise ValueError(
            "Invalid shortfall coverage"
        )

    for category in ("shortfall", "opportunity"):
        classified = sum(
            summary[f"{sign}_{category}_count"]
            for sign in (
                "positive",
                "negative",
                "zero",
            )
        )

        if classified != available:
            raise ValueError(
                f"{category} sign counts do not reconcile"
            )

    if (
        summary["completed_shortfall_bps_count"]
        + summary["incomplete_shortfall_bps_count"]
        != available
    ):
        raise ValueError(
            "Conditional shortfall counts do not reconcile"
        )

    if available > 0:
        execution = summary[
            "execution_contribution_bps_mean"
        ]

        opportunity = summary[
            "opportunity_contribution_bps_mean"
        ]

        shortfall = summary[
            "shortfall_bps_mean"
        ]

        if not math.isclose(
            shortfall,
            execution + opportunity,
            rel_tol=1e-10,
            abs_tol=1e-8,
        ):
            raise ValueError(
                "Mean financial decomposition failed"
            )

    for field, value in summary.items():
        if isinstance(value, float):
            if not math.isfinite(value):
                raise ValueError(
                    f"Non-finite summary value: {field}"
                )

def analyze_all(directory, reference_directory):
    summaries = []

    for filename in EXPECTED_ROWS:
        study = STUDY_NAMES[filename]

        path = directory / filename

        reference_path = (
            reference_directory / filename
        )

        print(f"\n=== {study} ===")

        validate_dataset(
            path,
            reference_path,
        )

        rows = read_dataset(
            path,
            EXPECTED_COLUMNS,
        )

        groups = group_observations(rows)

        if set(groups) != expected_configurations(filename):
            raise ValueError(
                f"Incorrect configuration coverage: {study}"
            )

        for configuration in sorted(groups):
            experiments = groups[configuration]

            for strategy in STRATEGIES:
                summary = summarize_strategy(
                    study,
                    configuration,
                    experiments,
                    strategy,
                )

                validate_strategy_summary(
                    summary
                )

                summaries.append(summary)

        print(
            f"Configurations: {len(groups):,}"
        )

        print(
            f"Observations: {len(rows):,}"
        )

        print(
            f"Strategy summaries: "
            f"{len(groups) * len(STRATEGIES):,}"
        )

    return summaries

def validate_analysis(summaries):
    expected_keys = {
        (
            STUDY_NAMES[filename],
            configuration,
            strategy,
        )
        for filename in EXPECTED_ROWS
        for configuration in expected_configurations(filename)
        for strategy in STRATEGIES
    }

    if len(summaries) != len(expected_keys):
        raise ValueError(
            f"Expected {len(expected_keys)} strategy summaries, "
            f"received {len(summaries)}"
        )

    observed_keys = set()

    total = 0

    for summary in summaries:
        configuration = configuration_key(summary)

        key = (
            summary["study"],
            configuration,
            summary["strategy"],
        )

        if key not in expected_keys:
            raise ValueError(
                f"Unexpected strategy summary: {key}"
            )

        if key in observed_keys:
            raise ValueError(
                f"Duplicate strategy summary: {key}"
            )

        observed_keys.add(key)

        if (
            summary["observations"]
            != EXPERIMENTS_PER_CONFIGURATION
        ):
            raise ValueError(
                f"Unexpected observation count: {key}"
            )

        validate_strategy_summary(summary)

        total += summary["observations"]

    if observed_keys != expected_keys:
        raise ValueError(
            "Incomplete strategy summary coverage"
        )

    if total != sum(EXPECTED_ROWS.values()):
        raise ValueError(
            "Unexpected combined observation count"
        )

def export_strategy_summary(summaries, directory):
    if not summaries:
        raise ValueError(
            "No strategy summaries to export"
        )

    directory.mkdir(
        parents=True,
        exist_ok=True,
    )

    path = directory / "strategy_summary.csv"

    with path.open(
        "w",
        encoding="utf-8",
        newline="",
    ) as file:
        writer = csv.DictWriter(
            file,
            fieldnames=list(summaries[0]),
        )

        writer.writeheader()
        writer.writerows(summaries)

    return path

def main():
    parser = argparse.ArgumentParser(
        description=(
            "Analyze RiskBook implementation shortfall "
            "and financial cost decomposition."
        )
    )

    parser.add_argument(
        "--directory",
        type=Path,
        default=DEFAULT_DIRECTORY,
    )

    parser.add_argument(
        "--reference-directory",
        type=Path,
        default=DEFAULT_REFERENCE_DIRECTORY,
    )

    parser.add_argument(
        "--output-directory",
        type=Path,
        default=DEFAULT_OUTPUT_DIRECTORY,
    )

    arguments = parser.parse_args()

    try:
        summaries = analyze_all(
            arguments.directory,
            arguments.reference_directory,
        )

        validate_analysis(summaries)

        output_path = export_strategy_summary(
            summaries,
            arguments.output_directory,
        )

        total = sum(
            row["observations"]
            for row in summaries
        )

        available = sum(
            row["available_shortfall_count"]
            for row in summaries
        )

        completed = sum(
            row["completed_count"]
            for row in summaries
        )

        print("\n=== Overall Strategy Analysis ===")

        print(f"Strategy summaries: {len(summaries):,}")
        print(f"Observations: {total:,}")
        print(f"Completed orders: {completed:,}")
        print(f"Available shortfall: {available:,}")
        print(f"Missing shortfall: {total - available:,}")

        print(
            f"Shortfall coverage: "
            f"{available / total:.2%}"
        )

        print(f"Output: {output_path}")

        print(
            "\nStrategy-level statistical analysis passed."
        )

        return 0

    except (
        ValidationError,
        ValueError,
        OSError,
        csv.Error,
    ) as exc:
        print(
            f"Analysis failed: {exc}",
            file=sys.stderr,
        )

        return 1


if __name__ == "__main__":
    sys.exit(main())