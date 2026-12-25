"""Analyze execution strategies across market activity conditions."""

from collections import Counter
import statistics

from analyze_strategy_order_size import (
    PARTICIPATION_BPS,
    STRATEGIES,
    analyze_comparison,
    summarize_strategy,
)

from analyze_strategy_participation import (
    COMPARISONS,
    write_csv,
)

from validate_strategy_market_activity import (
    ARRIVAL_RATES,
    DATA_DIRECTORY,
    EXECUTION_DURATIONS,
    validate_market_activity_dataset,
)


OUTPUT_DIRECTORY = (
    DATA_DIRECTORY / "market_activity_analysis"
)

PARENT_QUANTITY = 10_000
EXPERIMENTS_PER_CONFIGURATION = 100
BPS_SCALE = 10_000


def configuration_metadata(rate, duration):
    return {
        "arrival_rate": rate,
        "execution_seconds": duration,
        "expected_events": rate * duration,
    }


def analyze_pov_capacity(
    rate,
    duration,
    experiments,
):
    metadata = configuration_metadata(
        rate,
        duration,
    )

    diagnostics = []

    for seed in sorted(experiments):
        row = experiments[seed]["POV"]

        quantity = int(row["parent_quantity"])
        volume = int(row["external_traded_volume"])
        participation = int(row["participation_bps"])
        executed = int(row["executed_quantity"])

        if quantity != PARENT_QUANTITY:
            raise ValueError(
                f"Unexpected parent quantity at seed={seed}"
            )

        if participation != PARTICIPATION_BPS:
            raise ValueError(
                f"Unexpected participation at seed={seed}"
            )

        uncapped_capacity = (
            volume * participation
        ) // BPS_SCALE

        executable_capacity = min(
            quantity,
            uncapped_capacity,
        )

        required_volume = (
            quantity * BPS_SCALE + participation - 1
        ) // participation

        predicted_completion = int(
            volume >= required_volume
        )

        observed_completion = int(
            row["fully_executed"]
        )

        capacity_gap = executable_capacity - executed

        if capacity_gap < 0:
            raise ValueError(
                f"POV exceeded capacity at "
                f"rate={rate}, duration={duration}, "
                f"seed={seed}"
            )

        diagnostics.append({
            **metadata,
            "seed": seed,
            "parent_quantity": quantity,
            "participation_bps": participation,
            "external_traded_volume": volume,
            "required_external_volume": required_volume,
            "volume_surplus": volume - required_volume,
            "uncapped_capacity": uncapped_capacity,
            "executable_capacity": executable_capacity,
            "executed_quantity": executed,
            "capacity_gap": capacity_gap,
            "capacity_reached": int(capacity_gap == 0),
            "predicted_completion": predicted_completion,
            "observed_completion": observed_completion,
            "classification_mismatch": int(
                predicted_completion != observed_completion
            ),
        })

    return diagnostics


def summarize_configuration(
    rate,
    duration,
    experiments,
    strategy_rows,
    diagnostics,
):
    metadata = configuration_metadata(
        rate,
        duration,
    )

    count = len(experiments)

    completed_triples = sum(
        all(
            experiment[strategy]["fully_executed"] == "1"
            for strategy in STRATEGIES
        )
        for experiment in experiments.values()
    )

    result = {
        **metadata,
        "experiments": count,
        "parent_quantity": PARENT_QUANTITY,
        "participation_bps": PARTICIPATION_BPS,
        "fully_completed_triples": completed_triples,
        "triple_completion_rate": completed_triples / count,
    }

    for row in strategy_rows:
        prefix = row["strategy"].lower()

        result.update({
            f"{prefix}_completed_orders":
                row["completed_orders"],
            f"{prefix}_completion_rate":
                row["completion_rate"],
            f"{prefix}_mean_fill_rate":
                row["mean_fill_rate"],
            f"{prefix}_mean_unfilled_quantity":
                row["mean_unfilled_quantity"],
            f"{prefix}_mean_external_volume":
                row["mean_external_volume"],
            f"{prefix}_mean_cost_dollars":
                row["mean_cost_dollars"],
            f"{prefix}_mean_cost_bps":
                row["mean_cost_bps"],
        })

    result.update({
        "pov_predicted_completion_rate":
            statistics.mean(
                row["predicted_completion"]
                for row in diagnostics
            ),
        "pov_capacity_reached_count":
            sum(
                row["capacity_reached"]
                for row in diagnostics
            ),
        "pov_classification_mismatches":
            sum(
                row["classification_mismatch"]
                for row in diagnostics
            ),
        "pov_mean_capacity_gap":
            statistics.mean(
                row["capacity_gap"]
                for row in diagnostics
            ),
        "pov_mean_volume_surplus":
            statistics.mean(
                row["volume_surplus"]
                for row in diagnostics
            ),
    })

    return result


def analyze_market_activity(groups):
    strategy_rows = []
    comparison_rows = []
    paired_rows = []
    configuration_rows = []
    diagnostic_rows = []

    for rate in ARRIVAL_RATES:
        for duration in EXECUTION_DURATIONS:
            experiments = groups[(rate, duration)]

            metadata = configuration_metadata(
                rate,
                duration,
            )

            current_strategies = []

            for strategy in STRATEGIES:
                summary = summarize_strategy(
                    PARENT_QUANTITY,
                    strategy,
                    experiments,
                )

                record = {
                    **metadata,
                    **summary,
                }

                strategy_rows.append(record)
                current_strategies.append(record)

            for first, second in COMPARISONS:
                summary, pairs = analyze_comparison(
                    PARENT_QUANTITY,
                    experiments,
                    first,
                    second,
                )

                comparison_rows.append({
                    **metadata,
                    **summary,
                })

                paired_rows.extend(
                    {
                        **metadata,
                        **pair,
                    }
                    for pair in pairs
                )

            diagnostics = analyze_pov_capacity(
                rate,
                duration,
                experiments,
            )

            diagnostic_rows.extend(diagnostics)

            configuration_rows.append(
                summarize_configuration(
                    rate,
                    duration,
                    experiments,
                    current_strategies,
                    diagnostics,
                )
            )

    return {
        "strategy_summary": strategy_rows,
        "pairwise_summary": comparison_rows,
        "paired_observations": paired_rows,
        "configuration_summary": configuration_rows,
        "pov_capacity_diagnostics": diagnostic_rows,
    }


def validate_analysis(results):
    configuration_count = (
        len(ARRIVAL_RATES)
        * len(EXECUTION_DURATIONS)
    )

    experiment_count = (
        configuration_count
        * EXPERIMENTS_PER_CONFIGURATION
    )

    expected_counts = {
        "strategy_summary":
            configuration_count * len(STRATEGIES),
        "pairwise_summary":
            configuration_count * len(COMPARISONS),
        "configuration_summary":
            configuration_count,
        "pov_capacity_diagnostics":
            experiment_count,
    }

    for name, expected in expected_counts.items():
        actual = len(results[name])

        if actual != expected:
            raise ValueError(
                f"{name}: expected {expected} rows, "
                f"received {actual}"
            )

    expected_pairs = 0

    for row in results["pairwise_summary"]:
        comparable = row["comparable_pairs"]
        excluded = row["excluded_pairs"]

        if (
            comparable + excluded
            != EXPERIMENTS_PER_CONFIGURATION
        ):
            raise ValueError(
                f"Invalid pair accounting: {row}"
            )

        if (
            row["baseline_wins"]
            + row["alternative_wins"]
            + row["ties"]
            != comparable
        ):
            raise ValueError(
                f"Invalid win accounting: {row}"
            )

        expected_pairs += comparable

    if len(results["paired_observations"]) != expected_pairs:
        raise ValueError(
            "Paired observation count mismatch"
        )

    for row in results["strategy_summary"]:
        completed = row["completed_orders"]
        incomplete = row["incomplete_orders"]

        if (
            completed + incomplete
            != EXPERIMENTS_PER_CONFIGURATION
        ):
            raise ValueError(
                f"Invalid completion accounting: {row}"
            )

        if row["cost_observations"] != completed:
            raise ValueError(
                f"Invalid cost observation count: {row}"
            )

        if not 0 <= row["mean_fill_rate"] <= 1:
            raise ValueError(
                f"Invalid mean fill rate: {row}"
            )

        if not 0 <= row["completion_rate"] <= 1:
            raise ValueError(
                f"Invalid completion rate: {row}"
            )

        if completed == 0:
            if (
                row["mean_cost_dollars"] is not None
                or row["mean_cost_bps"] is not None
            ):
                raise ValueError(
                    "Cost reported for zero completed orders"
                )

    for row in results["configuration_summary"]:
        if row["pov_capacity_reached_count"] > row["experiments"]:
            raise ValueError(
                "Invalid POV capacity count"
            )

        if row["pov_mean_capacity_gap"] < 0:
            raise ValueError(
                "Negative mean POV capacity gap"
            )


def print_analysis(results):
    print("\n=== Market Activity Statistical Analysis ===")

    print("\nOutput datasets")

    for name, rows in results.items():
        print(f"{name}: {len(rows):,} rows")

    print("\n=== Completion by Configuration ===")

    print(
        f"{'Rate':>6}"
        f"{'Time':>7}"
        f"{'Events':>9}"
        f"{'Immediate':>12}"
        f"{'TWAP':>9}"
        f"{'POV':>9}"
        f"{'Triples':>10}"
    )

    for row in results["configuration_summary"]:
        print(
            f"{row['arrival_rate']:>6}"
            f"{row['execution_seconds']:>7}"
            f"{row['expected_events']:>9,}"
            f"{row['immediate_completion_rate']:>12.1%}"
            f"{row['twap_completion_rate']:>9.1%}"
            f"{row['pov_completion_rate']:>9.1%}"
            f"{row['fully_completed_triples']:>10}"
        )

    print("\n=== Overall Completion ===")

    completions = Counter()

    for row in results["strategy_summary"]:
        completions[row["strategy"]] += (
            row["completed_orders"]
        )

    total = (
        len(ARRIVAL_RATES)
        * len(EXECUTION_DURATIONS)
        * EXPERIMENTS_PER_CONFIGURATION
    )

    for strategy in STRATEGIES:
        completed = completions[strategy]

        print(
            f"{strategy}: {completed:,}/{total:,} "
            f"({completed / total:.2%})"
        )

    diagnostics = results["pov_capacity_diagnostics"]

    reached = sum(
        row["capacity_reached"]
        for row in diagnostics
    )

    mismatches = sum(
        row["classification_mismatch"]
        for row in diagnostics
    )

    triples = sum(
        row["fully_completed_triples"]
        for row in results["configuration_summary"]
    )

    print("\n=== POV Capacity Diagnostics ===")
    print(f"Capacity reached: {reached:,}/{len(diagnostics):,}")
    print(f"Classification mismatches: {mismatches:,}")

    print("\n=== Matched Comparisons ===")
    print(f"Fully completed triples: {triples:,}")

    print(
        f"Comparable pairs: "
        f"{len(results['paired_observations']):,}"
    )


def export_analysis(results):
    OUTPUT_DIRECTORY.mkdir(
        parents=True,
        exist_ok=True,
    )

    for name, rows in results.items():
        path = OUTPUT_DIRECTORY / f"{name}.csv"

        write_csv(
            path,
            rows,
        )

        print(f"Exported {path}")


def main():
    groups = validate_market_activity_dataset()

    results = analyze_market_activity(groups)

    validate_analysis(results)

    print_analysis(results)

    print("\n=== Exporting Analysis ===")

    export_analysis(results)

    print("\nMarket activity analysis completed successfully.")


if __name__ == "__main__":
    main()