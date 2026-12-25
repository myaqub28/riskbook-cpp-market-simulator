import csv
import statistics
import sys

import numpy as np

from scipy.stats import binomtest

from analyze_strategy_participation import (
    COMPARISONS,
    collect_pairs,
    safe_mean,
    safe_median,
    safe_stdev,
    student_interval,
    summarize_pairs,
    wilson_interval,
    write_csv,
)

from validate_strategy_order_size import (
    DATA_DIRECTORY,
    EXPECTED_QUANTITIES,
    EXPECTED_SEEDS,
    validate_order_size_dataset,
)


OUTPUT_DIRECTORY = DATA_DIRECTORY / "order_size_analysis"

STRATEGIES = (
    "Immediate",
    "TWAP",
    "POV",
)

PARTICIPATION_BPS = 1000


def percentile(values, probability):
    if not values:
        return None

    return float(
        np.percentile(
            values,
            probability,
        )
    )


def extract_values(rows, field):
    return [
        float(row[field])
        for row in rows
        if row[field] != ""
    ]


def summarize_strategy(
    quantity,
    strategy,
    experiments,
):
    rows = [
        experiments[seed][strategy]
        for seed in sorted(experiments)
    ]

    completed = [
        row for row in rows
        if row["fully_executed"] == "1"
    ]

    count = len(rows)
    completion_count = len(completed)

    completion_lower, completion_upper = wilson_interval(
        completion_count,
        count,
    )

    fill_rates = extract_values(
        rows,
        "fill_rate",
    )

    executed = extract_values(
        rows,
        "executed_quantity",
    )

    unfilled = extract_values(
        rows,
        "unfilled_quantity",
    )

    children = extract_values(
        rows,
        "child_order_count",
    )

    trades = extract_values(
        rows,
        "trade_count",
    )

    external_volume = extract_values(
        rows,
        "external_traded_volume",
    )

    participation = extract_values(
        rows,
        "realized_participation_rate",
    )

    costs = extract_values(
        completed,
        "execution_cost_dollars",
    )

    costs_bps = extract_values(
        completed,
        "execution_cost_bps",
    )

    if len(costs) != completion_count:
        raise ValueError(
            f"Missing completed execution cost for "
            f"{strategy}, quantity={quantity}"
        )

    if len(costs_bps) != completion_count:
        raise ValueError(
            f"Missing completed execution cost in bps for "
            f"{strategy}, quantity={quantity}"
        )

    cost_lower, cost_upper = student_interval(costs)

    bps_lower, bps_upper = student_interval(costs_bps)

    result = {
        "parent_quantity": quantity,
        "strategy": strategy,
        "experiments": count,
        "completed_orders": completion_count,
        "incomplete_orders": count - completion_count,
        "completion_rate": completion_count / count,
        "completion_wilson_lower": completion_lower,
        "completion_wilson_upper": completion_upper,
        "mean_fill_rate": statistics.mean(fill_rates),
        "median_fill_rate": statistics.median(fill_rates),
        "std_fill_rate": safe_stdev(fill_rates),
        "mean_executed_quantity": statistics.mean(executed),
        "mean_unfilled_quantity": statistics.mean(unfilled),
        "mean_child_orders": statistics.mean(children),
        "mean_trade_count": statistics.mean(trades),
        "mean_external_volume": statistics.mean(external_volume),
        "mean_realized_participation": safe_mean(participation),
        "cost_observations": len(costs),
        "mean_cost_dollars": safe_mean(costs),
        "median_cost_dollars": safe_median(costs),
        "std_cost_dollars": safe_stdev(costs),
        "p05_cost_dollars": percentile(costs, 5),
        "p95_cost_dollars": percentile(costs, 95),
        "cost_student_95_lower": cost_lower,
        "cost_student_95_upper": cost_upper,
        "mean_cost_bps": safe_mean(costs_bps),
        "median_cost_bps": safe_median(costs_bps),
        "std_cost_bps": safe_stdev(costs_bps),
        "p05_cost_bps": percentile(costs_bps, 5),
        "p95_cost_bps": percentile(costs_bps, 95),
        "bps_student_95_lower": bps_lower,
        "bps_student_95_upper": bps_upper,
    }

    return result


def calculate_sign_test(wins, losses):
    non_tied_pairs = wins + losses

    if non_tied_pairs == 0:
        return None

    result = binomtest(
        wins,
        non_tied_pairs,
        p=0.5,
        alternative="two-sided",
    )

    return float(result.pvalue)


def analyze_comparison(
    quantity,
    experiments,
    first,
    second,
):
    pairs = collect_pairs(
        PARTICIPATION_BPS,
        experiments,
        first,
        second,
    )

    summary = summarize_pairs(
        PARTICIPATION_BPS,
        first,
        second,
        pairs,
    )

    wins = summary["alternative_wins"]
    losses = summary["baseline_wins"]
    ties = summary["ties"]

    if wins + losses + ties != len(pairs):
        raise ValueError(
            f"Invalid comparison counts at "
            f"quantity={quantity}, {first} vs {second}"
        )

    bps = [
        row["savings_bps"]
        for row in pairs
    ]

    dollars = [
        row["savings_dollars"]
        for row in pairs
    ]

    result = {
        "parent_quantity": quantity,
        "total_experiments": len(experiments),
        "excluded_pairs": len(experiments) - len(pairs),
        **summary,
        "median_savings_bps": safe_median(bps),
        "std_savings_bps": safe_stdev(bps),
        "p05_savings_bps": percentile(bps, 5),
        "p95_savings_bps": percentile(bps, 95),
        "p05_savings_dollars": percentile(dollars, 5),
        "p95_savings_dollars": percentile(dollars, 95),
        "non_tied_pairs": wins + losses,
        "sign_test_pvalue": calculate_sign_test(
            wins,
            losses,
        ),
    }

    observations = [
        {
            "parent_quantity": quantity,
            **row,
        }
        for row in pairs
    ]

    return result, observations


def analyze_order_sizes(groups):
    strategy_results = []
    comparison_results = []
    paired_results = []

    for quantity in EXPECTED_QUANTITIES:
        experiments = groups[quantity]

        for strategy in STRATEGIES:
            result = summarize_strategy(
                quantity,
                strategy,
                experiments,
            )

            strategy_results.append(result)

        for first, second in COMPARISONS:
            summary, observations = analyze_comparison(
                quantity,
                experiments,
                first,
                second,
            )

            comparison_results.append(summary)
            paired_results.extend(observations)

    return (
        strategy_results,
        comparison_results,
        paired_results,
    )


def validate_analysis(
    strategy_results,
    comparison_results,
    paired_results,
):
    expected_strategy_rows = (
        len(EXPECTED_QUANTITIES)
        * len(STRATEGIES)
    )

    expected_comparison_rows = (
        len(EXPECTED_QUANTITIES)
        * len(COMPARISONS)
    )

    if len(strategy_results) != expected_strategy_rows:
        raise ValueError(
            "Unexpected strategy summary count"
        )

    if len(comparison_results) != expected_comparison_rows:
        raise ValueError(
            "Unexpected comparison summary count"
        )

    expected_pairs = sum(
        row["comparable_pairs"]
        for row in comparison_results
    )

    if len(paired_results) != expected_pairs:
        raise ValueError(
            "Unexpected paired observation count"
        )

    unique_pairs = {
        (
            row["parent_quantity"],
            row["seed"],
            row["baseline"],
            row["alternative"],
        )
        for row in paired_results
    }

    if len(unique_pairs) != len(paired_results):
        raise ValueError(
            "Duplicate paired observations"
        )

    for row in strategy_results:
        if row["experiments"] != len(EXPECTED_SEEDS):
            raise ValueError(
                "Incorrect strategy experiment count"
            )

        if (
            row["completed_orders"]
            + row["incomplete_orders"]
            != row["experiments"]
        ):
            raise ValueError(
                "Inconsistent order completion counts"
            )

        if row["cost_observations"] != row["completed_orders"]:
            raise ValueError(
                "Incorrect conditional cost sample size"
            )

        if row["cost_observations"] == 0:
            for field in (
                "mean_cost_dollars",
                "median_cost_dollars",
                "mean_cost_bps",
                "median_cost_bps",
            ):
                if row[field] is not None:
                    raise ValueError(
                        f"Unexpected unavailable cost: {field}"
                    )

        if not 0 <= row["mean_fill_rate"] <= 1:
            raise ValueError(
                "Invalid mean fill rate"
            )

        if not 0 <= row["completion_rate"] <= 1:
            raise ValueError(
                "Invalid completion rate"
            )

        total_quantity = (
            row["mean_executed_quantity"]
            + row["mean_unfilled_quantity"]
        )

        if abs(total_quantity - row["parent_quantity"]) > 1e-8:
            raise ValueError(
                "Mean quantity conservation failure"
            )

    for row in comparison_results:
        count = row["comparable_pairs"]

        if (
            count + row["excluded_pairs"]
            != row["total_experiments"]
        ):
            raise ValueError(
                "Incorrect comparable pair accounting"
            )

        if (
            row["alternative_wins"]
            + row["baseline_wins"]
            + row["ties"]
            != count
        ):
            raise ValueError(
                "Incorrect comparison outcome accounting"
            )

        if count == 0:
            for field in (
                "mean_savings_dollars",
                "mean_savings_bps",
                "alternative_win_rate",
                "student_95_lower",
                "student_95_upper",
                "bootstrap_95_lower",
                "bootstrap_95_upper",
                "sign_test_pvalue",
            ):
                if row[field] is not None:
                    raise ValueError(
                        f"Unexpected comparison value: {field}"
                    )

        pvalue = row["sign_test_pvalue"]

        if pvalue is not None and not 0 <= pvalue <= 1:
            raise ValueError(
                "Invalid sign test p-value"
            )


def format_value(value, precision=4):
    if value is None:
        return "N/A"

    return f"{value:.{precision}f}"


def print_strategy_summary(results):
    print()
    print("=== Strategy Performance ===")
    print()

    print(
        f"{'Quantity':>10}"
        f"{'Strategy':>12}"
        f"{'Fill':>11}"
        f"{'Complete':>12}"
        f"{'Cost ($)':>13}"
        f"{'Cost (bps)':>13}"
        f"{'Children':>11}"
    )

    print("-" * 82)

    previous_quantity = None

    for row in results:
        quantity = row["parent_quantity"]

        if previous_quantity is not None:
            if quantity != previous_quantity:
                print()

        cost = format_value(
            row["mean_cost_dollars"],
            2,
        )

        bps = format_value(
            row["mean_cost_bps"],
        )

        print(
            f"{quantity:>10,}"
            f"{row['strategy']:>12}"
            f"{row['mean_fill_rate']:>10.2%} "
            f"{row['completion_rate']:>11.2%} "
            f"{cost:>13}"
            f"{bps:>13}"
            f"{row['mean_child_orders']:>11.2f}"
        )

        previous_quantity = quantity


def print_comparison_summary(results):
    print()
    print("=== Paired Strategy Comparisons ===")
    print()

    print(
        f"{'Quantity':>10}"
        f"{'Comparison':>23}"
        f"{'Pairs':>8}"
        f"{'Savings ($)':>14}"
        f"{'Savings (bps)':>16}"
        f"{'Win rate':>12}"
    )

    print("-" * 83)

    previous_quantity = None

    for row in results:
        quantity = row["parent_quantity"]

        if previous_quantity is not None:
            if quantity != previous_quantity:
                print()

        comparison = (
            f"{row['baseline']} - "
            f"{row['alternative']}"
        )

        savings = format_value(
            row["mean_savings_dollars"],
            2,
        )

        bps = format_value(
            row["mean_savings_bps"],
        )

        win_rate = row["alternative_win_rate"]

        win_text = (
            f"{win_rate:.2%}"
            if win_rate is not None
            else "N/A"
        )

        print(
            f"{quantity:>10,}"
            f"{comparison:>23}"
            f"{row['comparable_pairs']:>8}"
            f"{savings:>14}"
            f"{bps:>16}"
            f"{win_text:>12}"
        )

        previous_quantity = quantity


def main():
    try:
        groups = validate_order_size_dataset()

        (
            strategy_results,
            comparison_results,
            paired_results,
        ) = analyze_order_sizes(groups)

        validate_analysis(
            strategy_results,
            comparison_results,
            paired_results,
        )

        OUTPUT_DIRECTORY.mkdir(
            parents=True,
            exist_ok=True,
        )

        write_csv(
            OUTPUT_DIRECTORY / "strategy_summary.csv",
            strategy_results,
        )

        write_csv(
            OUTPUT_DIRECTORY / "pairwise_summary.csv",
            comparison_results,
        )

        write_csv(
            OUTPUT_DIRECTORY / "paired_observations.csv",
            paired_results,
        )

        print("RiskBook | Three-Strategy Order Size Analysis")
        print()
        print(f"Parent quantities: {len(EXPECTED_QUANTITIES)}")
        print(f"Seeds per quantity: {len(EXPECTED_SEEDS)}")
        print(f"Strategy summaries: {len(strategy_results)}")
        print(f"Pairwise summaries: {len(comparison_results)}")
        print(f"Comparable paired observations: {len(paired_results)}")

        print_strategy_summary(strategy_results)

        print_comparison_summary(comparison_results)

        print()
        print("=== Analysis Validation ===")
        print("Strategy summary validation: PASSED")
        print("Pairwise summary validation: PASSED")
        print("Conditional cost accounting: PASSED")
        print("Paired observation uniqueness: PASSED")
        print("Quantity conservation: PASSED")

        print()
        print(f"Output directory: {OUTPUT_DIRECTORY}")
        print("Order-size statistical analysis completed.")

        return 0

    except (
        OSError,
        ValueError,
        ArithmeticError,
        csv.Error,
    ) as error:
        print(
            f"Analysis failed: {error}",
            file=sys.stderr,
        )

        return 1


if __name__ == "__main__":
    sys.exit(main())