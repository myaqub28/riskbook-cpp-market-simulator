"""Analyze POV participation sensitivity experiments."""

import csv
import statistics
import sys

from pathlib import Path

from scipy.stats import binomtest, t

from analyze_strategy_experiments import (
    BOOTSTRAP_SAMPLES,
    BOOTSTRAP_SEED,
    bootstrap_interval,
)

from validate_strategy_participation import (
    EXPECTED_RATES,
    validate_participation_dataset,
)


CONFIDENCE_LEVEL = 0.95
TIE_TOLERANCE = 1e-8

COMPARISONS = (
    ("Immediate", "TWAP"),
    ("Immediate", "POV"),
    ("TWAP", "POV"),
)


def write_csv(path, rows):
    if not rows:
        raise ValueError("Cannot export an empty dataset")

    with path.open(
        "w",
        encoding="utf-8",
        newline="",
    ) as file:
        writer = csv.DictWriter(
            file,
            fieldnames=list(rows[0]),
            lineterminator="\n",
        )

        writer.writeheader()
        writer.writerows(rows)


def wilson_interval(successes, total):
    if total == 0:
        return None, None

    interval = binomtest(
        successes,
        total,
    ).proportion_ci(
        confidence_level=CONFIDENCE_LEVEL,
        method="wilson",
    )

    return float(interval.low), float(interval.high)


def student_interval(values):
    count = len(values)

    if count < 2:
        return None, None

    mean = statistics.mean(values)
    std_dev = statistics.stdev(values)

    critical = float(
        t.ppf(
            (1.0 + CONFIDENCE_LEVEL) / 2.0,
            df=count - 1,
        )
    )

    margin = critical * std_dev / count**0.5

    return mean - margin, mean + margin


def safe_bootstrap_interval(values):
    if len(values) < 2:
        return None, None

    return bootstrap_interval(values)


def safe_mean(values):
    if not values:
        return None

    return statistics.mean(values)


def safe_median(values):
    if not values:
        return None

    return statistics.median(values)


def safe_stdev(values):
    if len(values) < 2:
        return None

    return statistics.stdev(values)


def summarize_participation(rate, experiments):
    rows = [
        experiments[seed]["POV"]
        for seed in sorted(experiments)
    ]

    completed = [
        row
        for row in rows
        if row["fully_executed"] == "1"
    ]

    fill_rates = [
        float(row["fill_rate"])
        for row in rows
    ]

    realized_rates = [
        float(row["realized_participation_rate"])
        for row in rows
        if row["realized_participation_rate"] != ""
    ]

    executed = [
        int(row["executed_quantity"])
        for row in rows
    ]

    unfilled = [
        int(row["unfilled_quantity"])
        for row in rows
    ]

    children = [
        int(row["child_order_count"])
        for row in rows
    ]

    trades = [
        int(row["trade_count"])
        for row in rows
    ]

    external_volume = [
        int(row["external_traded_volume"])
        for row in rows
    ]

    costs = [
        float(row["execution_cost_dollars"])
        for row in completed
        if row["execution_cost_dollars"] != ""
    ]

    costs_bps = [
        float(row["execution_cost_bps"])
        for row in completed
        if row["execution_cost_bps"] != ""
    ]

    completion_lower, completion_upper = (
        wilson_interval(
            len(completed),
            len(rows),
        )
    )

    fill_lower, fill_upper = student_interval(
        fill_rates
    )

    return {
        "participation_bps": rate,
        "target_participation": rate / 10000,
        "observations": len(rows),
        "completed_orders": len(completed),
        "incomplete_orders": len(rows) - len(completed),
        "completion_rate": len(completed) / len(rows),
        "completion_wilson_lower": completion_lower,
        "completion_wilson_upper": completion_upper,
        "mean_fill_rate": statistics.mean(fill_rates),
        "fill_rate_std_dev": statistics.stdev(fill_rates),
        "fill_rate_student_lower": fill_lower,
        "fill_rate_student_upper": fill_upper,
        "minimum_fill_rate": min(fill_rates),
        "maximum_fill_rate": max(fill_rates),
        "mean_executed_quantity": statistics.mean(executed),
        "mean_unfilled_quantity": statistics.mean(unfilled),
        "mean_child_orders": statistics.mean(children),
        "mean_trade_count": statistics.mean(trades),
        "mean_external_volume": statistics.mean(
            external_volume
        ),
        "mean_realized_participation": safe_mean(
            realized_rates
        ),
        "realized_participation_std_dev": safe_stdev(
            realized_rates
        ),
        "completed_cost_dollars_mean": safe_mean(costs),
        "completed_cost_dollars_median": safe_median(costs),
        "completed_cost_dollars_std_dev": safe_stdev(costs),
        "completed_cost_bps_mean": safe_mean(costs_bps),
        "completed_cost_bps_median": safe_median(costs_bps),
    }


def collect_pairs(
    rate,
    experiments,
    first,
    second,
):
    pairs = []

    for seed in sorted(experiments):
        group = experiments[seed]

        baseline = group[first]
        alternative = group[second]

        if baseline["fully_executed"] != "1":
            continue

        if alternative["fully_executed"] != "1":
            continue

        if not baseline["execution_cost_dollars"]:
            continue

        if not alternative["execution_cost_dollars"]:
            continue

        first_cost = float(
            baseline["execution_cost_dollars"]
        )

        second_cost = float(
            alternative["execution_cost_dollars"]
        )

        first_bps = float(
            baseline["execution_cost_bps"]
        )

        second_bps = float(
            alternative["execution_cost_bps"]
        )

        savings = first_cost - second_cost

        if savings > TIE_TOLERANCE:
            winner = second
        elif savings < -TIE_TOLERANCE:
            winner = first
        else:
            winner = "Tie"

        pairs.append({
            "participation_bps": rate,
            "seed": seed,
            "baseline": first,
            "alternative": second,
            "baseline_cost_dollars": first_cost,
            "alternative_cost_dollars": second_cost,
            "savings_dollars": savings,
            "savings_bps": first_bps - second_bps,
            "winner": winner,
        })

    return pairs


def summarize_pairs(
    rate,
    first,
    second,
    pairs,
):
    count = len(pairs)

    savings = [
        row["savings_dollars"]
        for row in pairs
    ]

    savings_bps = [
        row["savings_bps"]
        for row in pairs
    ]

    baseline_costs = [
        row["baseline_cost_dollars"]
        for row in pairs
    ]

    alternative_costs = [
        row["alternative_cost_dollars"]
        for row in pairs
    ]

    wins = sum(
        row["winner"] == second
        for row in pairs
    )

    losses = sum(
        row["winner"] == first
        for row in pairs
    )

    ties = count - wins - losses

    win_lower, win_upper = wilson_interval(
        wins,
        count,
    )

    student_lower, student_upper = (
        student_interval(savings)
    )

    bootstrap_lower, bootstrap_upper = (
        safe_bootstrap_interval(savings)
    )

    bps_student_lower, bps_student_upper = (
        student_interval(savings_bps)
    )

    bps_bootstrap_lower, bps_bootstrap_upper = (
        safe_bootstrap_interval(savings_bps)
    )

    baseline_mean = safe_mean(baseline_costs)
    mean_savings = safe_mean(savings)

    relative_reduction = None

    if baseline_mean is not None and baseline_mean > 0:
        relative_reduction = mean_savings / baseline_mean

    correlation = None

    if (
        count >= 2
        and statistics.stdev(baseline_costs) > 0
        and statistics.stdev(alternative_costs) > 0
    ):
        correlation = statistics.correlation(
            baseline_costs,
            alternative_costs,
        )

    return {
        "participation_bps": rate,
        "target_participation": rate / 10000,
        "baseline": first,
        "alternative": second,
        "comparable_pairs": count,
        "alternative_wins": wins,
        "baseline_wins": losses,
        "ties": ties,
        "alternative_win_rate": wins / count if count else None,
        "win_wilson_lower": win_lower,
        "win_wilson_upper": win_upper,
        "baseline_mean_cost": baseline_mean,
        "alternative_mean_cost": safe_mean(
            alternative_costs
        ),
        "mean_savings_dollars": mean_savings,
        "median_savings_dollars": safe_median(savings),
        "std_savings_dollars": safe_stdev(savings),
        "mean_savings_bps": safe_mean(savings_bps),
        "relative_cost_reduction": relative_reduction,
        "student_95_lower": student_lower,
        "student_95_upper": student_upper,
        "bootstrap_95_lower": bootstrap_lower,
        "bootstrap_95_upper": bootstrap_upper,
        "student_bps_95_lower": bps_student_lower,
        "student_bps_95_upper": bps_student_upper,
        "bootstrap_bps_95_lower": bps_bootstrap_lower,
        "bootstrap_bps_95_upper": bps_bootstrap_upper,
        "pearson_correlation": correlation,
        "bootstrap_samples": BOOTSTRAP_SAMPLES,
        "bootstrap_seed": BOOTSTRAP_SEED,
    }


def print_summary(summary, comparison):
    rate = summary["target_participation"]

    print(f"\n=== Participation target {rate:.1%} ===")

    print(
        f"Mean fill rate: "
        f"{summary['mean_fill_rate']:.4%}"
    )

    print(
        f"Completion rate: "
        f"{summary['completion_rate']:.2%}"
    )

    print(
        "Completion Wilson 95% CI: "
        f"[{summary['completion_wilson_lower']:.4%}, "
        f"{summary['completion_wilson_upper']:.4%}]"
    )

    print(
        f"Mean unfilled shares: "
        f"{summary['mean_unfilled_quantity']:.2f}"
    )

    print(
        f"Mean child orders: "
        f"{summary['mean_child_orders']:.2f}"
    )

    print(
        f"Comparable TWAP-POV pairs: "
        f"{comparison['comparable_pairs']}"
    )

    if comparison["comparable_pairs"] == 0:
        print("POV win rate: N/A")
        print("Mean POV savings: N/A")
        return

    print(
        f"POV win rate: "
        f"{comparison['alternative_win_rate']:.2%}"
    )

    print(
        "Win rate Wilson 95% CI: "
        f"[{comparison['win_wilson_lower']:.4%}, "
        f"{comparison['win_wilson_upper']:.4%}]"
    )

    print(
        f"Mean POV savings: "
        f"${comparison['mean_savings_dollars']:.4f}"
    )

    if comparison["student_95_lower"] is not None:
        print(
            "Savings Student 95% CI: "
            f"[${comparison['student_95_lower']:.4f}, "
            f"${comparison['student_95_upper']:.4f}]"
        )

        print(
            "Savings bootstrap 95% CI: "
            f"[${comparison['bootstrap_95_lower']:.4f}, "
            f"${comparison['bootstrap_95_upper']:.4f}]"
        )


def main():
    if len(sys.argv) != 4:
        print(
            "Usage: python3 analyze_strategy_participation.py "
            "<participation.csv> <baseline.csv> "
            "<output_directory>",
            file=sys.stderr,
        )
        return 1

    dataset_path = Path(sys.argv[1])
    baseline_path = Path(sys.argv[2])
    output_directory = Path(sys.argv[3])

    try:
        groups = validate_participation_dataset(
            dataset_path,
            baseline_path,
        )

        output_directory.mkdir(
            parents=True,
            exist_ok=True,
        )

        summaries = []
        comparisons = []
        all_pairs = []

        print(
            "RiskBook | Participation Sensitivity Analysis"
        )

        for rate in EXPECTED_RATES:
            experiments = groups[rate]

            summary = summarize_participation(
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

        write_csv(
            output_directory / "participation_summary.csv",
            summaries,
        )

        write_csv(
            output_directory / "participation_pairwise.csv",
            comparisons,
        )

        write_csv(
            output_directory / "participation_savings.csv",
            all_pairs,
        )

        print("\nStatistical analysis completed.")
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