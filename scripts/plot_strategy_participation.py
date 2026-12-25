"""Visualize RiskBook POV participation sensitivity research."""

import csv
from pathlib import Path

import matplotlib

matplotlib.use("Agg")

import matplotlib.pyplot as plt
import numpy as np

from matplotlib.ticker import (
    FuncFormatter,
    MaxNLocator,
    PercentFormatter,
)

from plot_execution_results import (
    configure_style,
    save_figure,
)

from validate_strategy_participation import (
    EXPECTED_RATES,
    validate_participation_dataset,
)


PROJECT_ROOT = Path(__file__).resolve().parent.parent

DATA_DIRECTORY = (
    PROJECT_ROOT / "data" / "experiments"
)

ANALYSIS_DIRECTORY = (
    DATA_DIRECTORY / "participation_analysis"
)

POV_COLOR = "#1D4ED8"
TWAP_COLOR = "#0F766E"
SLATE_COLOR = "#475569"
TEXT_COLOR = "#0F172A"
GRID_COLOR = "#CBD5E1"
REFERENCE_COLOR = "#64748B"
WARNING_COLOR = "#B45309"


def read_csv(path):
    with path.open(
        encoding="utf-8",
        newline="",
    ) as file:
        return list(csv.DictReader(file))


def numeric_array(rows, field):
    return np.array([
        float(row[field])
        if row[field] != ""
        else np.nan
        for row in rows
    ])


def load_data():
    groups = validate_participation_dataset(
        DATA_DIRECTORY / "strategy_participation.csv",
        DATA_DIRECTORY / "strategy_baseline.csv",
    )

    summary = sorted(
        read_csv(
            ANALYSIS_DIRECTORY / "participation_summary.csv"
        ),
        key=lambda row: int(row["participation_bps"]),
    )

    comparisons = read_csv(
        ANALYSIS_DIRECTORY / "participation_pairwise.csv"
    )

    pairs = sorted(
        (
            row for row in comparisons
            if row["baseline"] == "TWAP"
            and row["alternative"] == "POV"
        ),
        key=lambda row: int(row["participation_bps"]),
    )

    for rows in (summary, pairs):
        rates = tuple(
            int(row["participation_bps"])
            for row in rows
        )

        if rates != tuple(EXPECTED_RATES):
            raise ValueError(
                "Unexpected participation configurations"
            )

    for rate, row, pair in zip(
        EXPECTED_RATES,
        summary,
        pairs,
    ):
        experiments = groups[rate]

        completed = sum(
            group["POV"]["fully_executed"] == "1"
            for group in experiments.values()
        )

        if completed != int(row["completed_orders"]):
            raise ValueError(
                f"Completion mismatch at rate {rate}"
            )

        savings = [
            float(group["TWAP"]["execution_cost_dollars"])
            - float(group["POV"]["execution_cost_dollars"])
            for group in experiments.values()
            if group["TWAP"]["fully_executed"] == "1"
            and group["POV"]["fully_executed"] == "1"
            and group["TWAP"]["execution_cost_dollars"]
            and group["POV"]["execution_cost_dollars"]
        ]

        if len(savings) != int(pair["comparable_pairs"]):
            raise ValueError(
                f"Comparison count mismatch at rate {rate}"
            )

        if savings and not np.isclose(
            np.mean(savings),
            float(pair["mean_savings_dollars"]),
            rtol=0,
            atol=1e-8,
        ):
            raise ValueError(
                f"Savings mismatch at rate {rate}"
            )

    return {
        "target": numeric_array(
            summary,
            "target_participation",
        ),
        "fill": numeric_array(
            summary,
            "mean_fill_rate",
        ),
        "completion": numeric_array(
            summary,
            "completion_rate",
        ),
        "completion_lower": numeric_array(
            summary,
            "completion_wilson_lower",
        ),
        "completion_upper": numeric_array(
            summary,
            "completion_wilson_upper",
        ),
        "children": numeric_array(
            summary,
            "mean_child_orders",
        ),
        "realized": numeric_array(
            summary,
            "mean_realized_participation",
        ),
        "cost": numeric_array(
            summary,
            "completed_cost_dollars_mean",
        ),
        "savings": numeric_array(
            pairs,
            "mean_savings_dollars",
        ),
        "savings_lower": numeric_array(
            pairs,
            "student_95_lower",
        ),
        "savings_upper": numeric_array(
            pairs,
            "student_95_upper",
        ),
        "wins": numeric_array(
            pairs,
            "alternative_win_rate",
        ),
        "wins_lower": numeric_array(
            pairs,
            "win_wilson_lower",
        ),
        "wins_upper": numeric_array(
            pairs,
            "win_wilson_upper",
        ),
        "pairs": numeric_array(
            pairs,
            "comparable_pairs",
        ),
    }

def dollar_label(value, position):
    if value < 0:
        return f"−${abs(value):,.0f}"

    return f"${value:,.0f}"


def dollar_text(value):
    if value < 0:
        return f"−${abs(value):,.2f}"

    return f"${value:,.2f}"


def add_grid(axis):
    axis.set_axisbelow(True)

    axis.grid(
        True,
        axis="y",
        color=GRID_COLOR,
        linestyle="--",
        linewidth=0.8,
        alpha=0.6,
    )


def configure_target_axis(axis, data):
    positions = np.arange(len(data["target"]))

    labels = [
        f"{rate * 100:g}%"
        for rate in data["target"]
    ]

    axis.set_xticks(positions, labels)

    axis.set_xlim(
        -0.45,
        len(positions) - 0.55,
    )

    axis.set_xlabel("Target POV participation")

    add_grid(axis)

    return positions


def configure_percentage_axis(axis):
    axis.yaxis.set_major_formatter(
        PercentFormatter(1.0, decimals=0)
    )

    axis.set_ylim(-0.035, 1.15)


def draw_interval(
    axis,
    positions,
    values,
    lower,
    upper,
    color,
    label,
):
    valid = (
        np.isfinite(values)
        & np.isfinite(lower)
        & np.isfinite(upper)
    )

    lower_error = np.maximum(
        0,
        values[valid] - lower[valid],
    )

    upper_error = np.maximum(
        0,
        upper[valid] - values[valid],
    )

    axis.errorbar(
        positions[valid],
        values[valid],
        yerr=[lower_error, upper_error],
        fmt="o-",
        color=color,
        linewidth=2.3,
        markersize=7,
        markeredgecolor="white",
        markeredgewidth=0.8,
        capsize=5,
        elinewidth=1.6,
        label=label,
        zorder=3,
    )


def annotate_missing(axis, positions, values):
    for position, value in zip(positions, values):
        if not np.isfinite(value):
            axis.text(
                position,
                0.48,
                "N/A",
                transform=axis.get_xaxis_transform(),
                ha="center",
                va="center",
                color=REFERENCE_COLOR,
                fontsize=10,
                fontweight="bold",
            )

def draw_fill_rate(axis, data):
    positions = configure_target_axis(axis, data)

    values = data["fill"]

    axis.plot(
        positions,
        values,
        color=POV_COLOR,
        linewidth=2.5,
        marker="o",
        markersize=8,
        markeredgecolor="white",
        markeredgewidth=1,
    )

    for position, value in zip(positions, values):
        axis.annotate(
            f"{value:.2%}",
            (position, value),
            xytext=(0, 10),
            textcoords="offset points",
            ha="center",
            fontsize=9,
            color=TEXT_COLOR,
            fontweight="bold",
        )

    axis.set_title(
        "Mean POV fill rate",
        pad=14,
    )

    axis.set_ylabel("Mean fraction of shares executed")

    configure_percentage_axis(axis)

def draw_completion(axis, data):
    positions = configure_target_axis(axis, data)

    values = data["completion"]

    draw_interval(
        axis,
        positions,
        values,
        data["completion_lower"],
        data["completion_upper"],
        TWAP_COLOR,
        "95% Wilson interval",
    )

    for position, value, upper in zip(
        positions,
        values,
        data["completion_upper"],
    ):
        axis.annotate(
            f"{value:.0%}",
            (position, upper),
            xytext=(0, 9),
            textcoords="offset points",
            ha="center",
            color=TEXT_COLOR,
            fontsize=10,
            fontweight="bold",
        )

    axis.set_title(
        "POV order completion probability",
        pad=14,
    )

    axis.set_ylabel("Fully completed parent orders")

    configure_percentage_axis(axis)

    axis.legend(
        loc="upper left",
        fontsize=9,
    )

def draw_savings(axis, data):
    positions = configure_target_axis(axis, data)

    values = data["savings"]

    axis.axhline(
        0,
        color=REFERENCE_COLOR,
        linestyle="--",
        linewidth=1.5,
        label="Equal execution cost",
    )

    draw_interval(
        axis,
        positions,
        values,
        data["savings_lower"],
        data["savings_upper"],
        POV_COLOR,
        "95% Student's t interval",
    )

    annotate_missing(axis, positions, values)

    for position, value, upper in zip(
        positions,
        values,
        data["savings_upper"],
    ):
        if not np.isfinite(value):
            continue

        axis.annotate(
            dollar_text(value),
            (position, upper),
            xytext=(0, 9),
            textcoords="offset points",
            ha="center",
            fontsize=9,
            color=TEXT_COLOR,
            fontweight="bold",
        )

    axis.yaxis.set_major_formatter(
        FuncFormatter(dollar_label)
    )

    axis.set_title(
        "Mean POV savings relative to TWAP",
        pad=14,
    )

    axis.set_ylabel("TWAP cost minus POV cost (USD)")

    axis.margins(y=0.20)

    axis.legend(
        loc="lower left",
        fontsize=9,
    )

def draw_win_rate(axis, data):
    positions = configure_target_axis(axis, data)

    values = data["wins"]

    draw_interval(
        axis,
        positions,
        values,
        data["wins_lower"],
        data["wins_upper"],
        TWAP_COLOR,
        "95% Wilson interval",
    )

    annotate_missing(axis, positions, values)

    for position, value, upper in zip(
        positions,
        values,
        data["wins_upper"],
    ):
        if not np.isfinite(value):
            continue

        axis.annotate(
            f"{value:.0%}",
            (position, upper),
            xytext=(0, 9),
            textcoords="offset points",
            ha="center",
            fontsize=10,
            fontweight="bold",
            color=TEXT_COLOR,
        )

    axis.set_title(
        "POV win rate against TWAP",
        pad=14,
    )

    axis.set_ylabel("Win rate among comparable pairs")

    configure_percentage_axis(axis)

    axis.legend(
        loc="upper right",
        fontsize=9,
    )

    axis.text(
        0.02,
        0.90,
        "6.5% target uses 72 comparable pairs\n"
        "Higher targets use 100 pairs each",
        transform=axis.transAxes,
        fontsize=9,
        color=REFERENCE_COLOR,
        va="top",
    )

def draw_child_orders(axis, data):
    positions = configure_target_axis(axis, data)

    values = data["children"]

    bars = axis.bar(
        positions,
        values,
        width=0.65,
        color=POV_COLOR,
        alpha=0.9,
    )

    axis.axhline(
        12,
        color=TWAP_COLOR,
        linestyle="--",
        linewidth=1.8,
        label="TWAP schedule (12 orders)",
    )

    axis.bar_label(
        bars,
        labels=[
            f"{value:.2f}"
            for value in values
        ],
        padding=6,
        fontsize=10,
        color=TEXT_COLOR,
        fontweight="bold",
    )

    axis.set_title(
        "Mean POV child-order count",
        pad=14,
    )

    axis.set_ylabel("Mean submitted child orders")

    axis.set_ylim(0, 15)

    axis.yaxis.set_major_locator(
        MaxNLocator(integer=True)
    )

    axis.legend(
        loc="upper right",
        fontsize=9,
    )

def draw_realized_participation(axis, data):
    target = data["target"]
    realized = data["realized"]

    maximum = max(target) * 1.08

    axis.plot(
        [0, maximum],
        [0, maximum],
        color=REFERENCE_COLOR,
        linestyle="--",
        linewidth=1.8,
        label="Realized equals target",
    )

    axis.plot(
        target,
        realized,
        color=POV_COLOR,
        linewidth=2.5,
        marker="o",
        markersize=7,
        markeredgecolor="white",
        markeredgewidth=0.8,
        label="Mean realized participation",
    )

    axis.set_xlim(0, maximum)
    axis.set_ylim(0, maximum)

    axis.xaxis.set_major_formatter(
        PercentFormatter(1.0, decimals=0)
    )

    axis.yaxis.set_major_formatter(
        PercentFormatter(1.0, decimals=0)
    )

    axis.set_title(
        "Target versus realized participation",
        pad=14,
    )

    axis.set_xlabel("Target POV participation")

    axis.set_ylabel(
        "Mean full-window external participation"
    )

    axis.legend(
        loc="upper left",
        fontsize=9,
    )

    add_grid(axis)

def draw_cost_completion(axis, data):
    completion = data["completion"]
    costs = data["cost"]
    targets = data["target"]

    valid = np.isfinite(costs)

    x = completion[valid]
    y = costs[valid]
    rates = targets[valid]

    axis.plot(
        x,
        y,
        color=GRID_COLOR,
        linewidth=1.8,
        zorder=1,
    )

    points = axis.scatter(
        x,
        y,
        c=rates,
        cmap="viridis",
        s=110,
        edgecolor="white",
        linewidth=1.0,
        zorder=3,
    )

    for index, (probability, cost, target) in enumerate(
        zip(x, y, rates)
    ):
        offset = (
            (12, 0)
            if probability < 0.99
            else (-12, 0)
        )

        alignment = (
            "left"
            if probability < 0.99
            else "right"
        )

        axis.annotate(
            f"{target * 100:g}%",
            (probability, cost),
            xytext=offset,
            textcoords="offset points",
            ha=alignment,
            va="center",
            fontsize=10,
            color=TEXT_COLOR,
            fontweight="bold",
        )

    colorbar = axis.figure.colorbar(
        points,
        ax=axis,
        shrink=0.85,
    )

    colorbar.set_label("Target participation")

    colorbar.ax.yaxis.set_major_formatter(
        PercentFormatter(1.0, decimals=1)
    )

    axis.xaxis.set_major_formatter(
        PercentFormatter(1.0, decimals=0)
    )

    axis.yaxis.set_major_formatter(
        FuncFormatter(dollar_label)
    )

    axis.set_xlim(0.65, 1.05)
    axis.margins(y=0.20)

    axis.set_title(
        "Execution cost and completion trade-off",
        pad=14,
    )

    axis.set_xlabel("POV completion probability")

    axis.set_ylabel(
        "Mean cost among completed orders (USD)"
    )

    axis.text(
        0.025,
        0.96,
        "Targets without completed orders excluded",
        transform=axis.transAxes,
        va="top",
        fontsize=9,
        color=REFERENCE_COLOR,
    )

    add_grid(axis)

def plot_individual_figures(data):
    figures = (
        (
            "participation_fill_rate",
            draw_fill_rate,
        ),
        (
            "participation_completion",
            draw_completion,
        ),
        (
            "participation_execution_savings",
            draw_savings,
        ),
        (
            "participation_win_rate",
            draw_win_rate,
        ),
        (
            "participation_child_orders",
            draw_child_orders,
        ),
        (
            "participation_realized",
            draw_realized_participation,
        ),
        (
            "participation_cost_completion",
            draw_cost_completion,
        ),
    )

    for filename, draw_function in figures:
        figure, axis = plt.subplots(
            figsize=(11, 6.5),
            layout="constrained",
        )

        draw_function(axis, data)

        save_figure(figure, filename)


def plot_dashboard(data):
    figure, axes = plt.subplots(
        2,
        2,
        figsize=(19, 13),
        layout="constrained",
    )

    figure.suptitle(
        "RiskBook | POV Participation Sensitivity",
        fontsize=23,
        fontweight="bold",
        color=TEXT_COLOR,
    )

    draw_fill_rate(axes[0, 0], data)
    draw_completion(axes[0, 1], data)
    draw_savings(axes[1, 0], data)
    draw_win_rate(axes[1, 1], data)

    for axis in axes.flat:
        axis.title.set_fontsize(15)

    save_figure(
        figure,
        "participation_analysis_overview",
    )


def main():
    configure_style()

    data = load_data()

    print("RiskBook | Participation Sensitivity Figures")
    print()

    plot_individual_figures(data)
    plot_dashboard(data)

    print()
    print("Generated eight research figures.")
    print("Exported PNG and SVG formats.")


if __name__ == "__main__":
    main()

