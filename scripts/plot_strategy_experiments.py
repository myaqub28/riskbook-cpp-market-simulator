"""Visualize RiskBook three-strategy baseline experiments."""

import csv
from pathlib import Path

import matplotlib

matplotlib.use("Agg")

import matplotlib.pyplot as plt
import numpy as np

from matplotlib.ticker import (
    MaxNLocator,
    PercentFormatter,
    StrMethodFormatter,
)

from plot_execution_results import (
    configure_style,
    save_figure,
)

from validate_strategy_experiments import (
    read_dataset,
    validate_dataset,
)


PROJECT_ROOT = Path(__file__).resolve().parent.parent

DATA_DIRECTORY = (
    PROJECT_ROOT / "data" / "experiments"
)

ANALYSIS_DIRECTORY = DATA_DIRECTORY / "analysis"

STRATEGIES = ("Immediate", "TWAP", "POV")

COLORS = {
    "Immediate": "#475569",
    "TWAP": "#0F766E",
    "POV": "#1D4ED8",
}

TEXT_COLOR = "#0F172A"
GRID_COLOR = "#CBD5E1"
REFERENCE_COLOR = "#64748B"

COMPARISONS = (
    ("Immediate", "TWAP"),
    ("Immediate", "POV"),
    ("TWAP", "POV"),
)

PAIR_COLORS = (
    "#0F766E",
    "#1D4ED8",
    "#7C3AED",
)


def read_csv(path):
    with path.open(
        encoding="utf-8",
        newline="",
    ) as file:
        return list(csv.DictReader(file))


def load_data():
    rows = read_dataset(
        DATA_DIRECTORY / "strategy_baseline.csv"
    )

    validate_dataset(rows)

    if any(row["fully_executed"] != "1" for row in rows):
        raise ValueError(
            "Baseline figures require fully completed orders"
        )

    data = {}

    for strategy in STRATEGIES:
        selected = sorted(
            (
                row for row in rows
                if row["strategy"] == strategy
            ),
            key=lambda row: int(row["seed"]),
        )

        data[strategy] = {
            "seed": np.array([
                int(row["seed"])
                for row in selected
            ]),
            "cost": np.array([
                float(row["execution_cost_dollars"])
                for row in selected
            ]),
            "bps": np.array([
                float(row["execution_cost_bps"])
                for row in selected
            ]),
            "children": np.array([
                int(row["child_order_count"])
                for row in selected
            ]),
            "participation": np.array([
                float(row["realized_participation_rate"])
                for row in selected
            ]),
        }

    pairwise_rows = read_csv(
        ANALYSIS_DIRECTORY / "strategy_pairwise.csv"
    )

    if len(pairwise_rows) != len(COMPARISONS):
        raise ValueError("Unexpected pairwise summary count")

    pairwise = {
        (row["baseline"], row["alternative"]): row
        for row in pairwise_rows
    }

    if set(pairwise) != set(COMPARISONS):
        raise ValueError("Unexpected strategy comparisons")

    for first, second in COMPARISONS:
        if not np.array_equal(
            data[first]["seed"],
            data[second]["seed"],
        ):
            raise ValueError("Mismatched experiment seeds")

        savings = (
            data[first]["cost"] -
            data[second]["cost"]
        )

        summary = pairwise[(first, second)]

        if not np.isclose(
            savings.mean(),
            float(summary["savings_dollars_mean"]),
            rtol=0,
            atol=1e-8,
        ):
            raise ValueError(
                "Inconsistent pairwise savings summary"
            )

    return data, pairwise


def add_grid(axis, direction="y"):
    axis.set_axisbelow(True)

    axis.grid(
        True,
        axis=direction,
        linestyle="--",
        linewidth=0.8,
        alpha=0.55,
        color=GRID_COLOR,
    )


def format_dollars(axis):
    axis.yaxis.set_major_formatter(
        StrMethodFormatter("${x:,.0f}")
    )


def strategy_arrays(data, field):
    return [
        data[strategy][field]
        for strategy in STRATEGIES
    ]

def draw_cost_boxplot(axis, data):
    boxes = axis.boxplot(
        strategy_arrays(data, "cost"),
        tick_labels=STRATEGIES,
        patch_artist=True,
        showmeans=True,
        widths=0.55,
        medianprops={
            "color": "white",
            "linewidth": 2.4,
        },
        meanprops={
            "marker": "D",
            "markerfacecolor": "white",
            "markeredgecolor": TEXT_COLOR,
            "markersize": 7,
        },
        whiskerprops={
            "color": REFERENCE_COLOR,
            "linewidth": 1.4,
        },
        capprops={
            "color": REFERENCE_COLOR,
            "linewidth": 1.4,
        },
        flierprops={
            "marker": "o",
            "markersize": 4,
            "alpha": 0.6,
        },
    )

    for box, strategy in zip(
        boxes["boxes"],
        STRATEGIES,
    ):
        box.set_facecolor(COLORS[strategy])
        box.set_edgecolor(COLORS[strategy])
        box.set_alpha(0.9)

    axis.set_title(
        "Execution cost comparison",
        pad=14,
    )

    axis.set_ylabel("Execution cost (USD)")

    format_dollars(axis)
    add_grid(axis)

    axis.text(
        0.015,
        0.025,
        "White line = median    Diamond = mean",
        transform=axis.transAxes,
        fontsize=9,
        color=REFERENCE_COLOR,
    )

    axis.margins(y=0.15)


def plot_cost_boxplot(data):
    figure, axis = plt.subplots(
        figsize=(10, 6.5),
        layout="constrained",
    )

    draw_cost_boxplot(axis, data)

    save_figure(
        figure,
        "strategy_cost_comparison",
    )

def draw_cost_distributions(axis, data):
    combined = np.concatenate(
        strategy_arrays(data, "cost")
    )

    bins = np.linspace(
        combined.min(),
        combined.max(),
        19,
    )

    for strategy in STRATEGIES:
        values = data[strategy]["cost"]
        color = COLORS[strategy]

        axis.hist(
            values,
            bins=bins,
            color=color,
            alpha=0.25,
            edgecolor="white",
            linewidth=0.8,
        )

        axis.hist(
            values,
            bins=bins,
            histtype="step",
            color=color,
            linewidth=1.8,
            label=(
                f"{strategy} "
                f"(mean ${values.mean():,.2f})"
            ),
        )

        axis.axvline(
            values.mean(),
            color=color,
            linestyle="--",
            linewidth=1.7,
        )

    axis.set_title(
        "Execution cost distributions",
        pad=14,
    )

    axis.set_xlabel("Execution cost (USD)")
    axis.set_ylabel("Number of experiments")

    axis.xaxis.set_major_formatter(
        StrMethodFormatter("${x:,.0f}")
    )

    axis.yaxis.set_major_locator(
        MaxNLocator(integer=True)
    )

    axis.legend(fontsize=9)

    axis.margins(y=0.20)

    add_grid(axis)


def plot_cost_distributions(data):
    figure, axis = plt.subplots(
        figsize=(11, 6.5),
        layout="constrained",
    )

    draw_cost_distributions(axis, data)

    save_figure(
        figure,
        "strategy_cost_distributions",
    )

def draw_paired_costs(
    axis,
    data,
    first,
    second,
):
    x = data[first]["cost"]
    y = data[second]["cost"]

    lower = min(x.min(), y.min()) - 25
    upper = max(x.max(), y.max()) + 25

    correlation = np.corrcoef(x, y)[0, 1]

    win_rate = np.mean(y < x - 1e-8)

    axis.plot(
        [lower, upper],
        [lower, upper],
        color=REFERENCE_COLOR,
        linestyle="--",
        linewidth=1.6,
        label="Equal cost",
    )

    axis.scatter(
        x,
        y,
        color=COLORS[second],
        s=34,
        alpha=0.8,
        edgecolor="white",
        linewidth=0.5,
    )

    axis.set_xlim(lower, upper)
    axis.set_ylim(lower, upper)

    axis.set_aspect("equal", adjustable="box")

    axis.set_title(
        f"{first} vs {second}",
        fontsize=14,
        pad=12,
    )

    axis.set_xlabel(f"{first} cost (USD)")
    axis.set_ylabel(f"{second} cost (USD)")

    axis.xaxis.set_major_formatter(
        StrMethodFormatter("${x:,.0f}")
    )

    format_dollars(axis)
    add_grid(axis, "both")

    axis.legend(
        loc="upper left",
        fontsize=9,
    )

    axis.text(
        0.96,
        0.04,
        (
            f"Pearson r = {correlation:.3f}\n"
            f"{second} wins = {win_rate:.0%}"
        ),
        transform=axis.transAxes,
        ha="right",
        va="bottom",
        fontsize=9,
        color=TEXT_COLOR,
        bbox={
            "boxstyle": "round,pad=0.4",
            "facecolor": "white",
            "edgecolor": GRID_COLOR,
            "alpha": 0.95,
        },
    )


def plot_paired_costs(data):
    figure, axes = plt.subplots(
        1,
        3,
        figsize=(18, 6.5),
        layout="constrained",
    )

    figure.suptitle(
        "Paired execution costs across 100 matched simulations",
        fontsize=19,
        fontweight="bold",
        color=TEXT_COLOR,
    )

    for axis, (first, second) in zip(
        axes,
        COMPARISONS,
    ):
        draw_paired_costs(
            axis,
            data,
            first,
            second,
        )

    save_figure(
        figure,
        "strategy_paired_costs",
    )

def draw_savings_distribution(
    axis,
    data,
    first,
    second,
    color,
):
    savings = (
        data[first]["cost"] -
        data[second]["cost"]
    )

    mean = savings.mean()

    axis.hist(
        savings,
        bins=14,
        color=color,
        alpha=0.85,
        edgecolor="white",
        linewidth=1.0,
    )

    axis.axvline(
        0,
        color=REFERENCE_COLOR,
        linestyle=":",
        linewidth=1.8,
        label="Equal cost",
    )

    axis.axvline(
        mean,
        color=TEXT_COLOR,
        linestyle="--",
        linewidth=2,
        label=f"Mean = ${mean:,.2f}",
    )

    axis.set_title(
        f"{first} minus {second}",
        fontsize=14,
        pad=12,
    )

    axis.set_xlabel("Paired savings (USD)")
    axis.set_ylabel("Number of experiments")

    axis.xaxis.set_major_formatter(
        StrMethodFormatter("${x:,.0f}")
    )

    axis.yaxis.set_major_locator(
        MaxNLocator(integer=True)
    )

    axis.legend(fontsize=9)
    axis.margins(y=0.25)

    add_grid(axis)


def plot_savings_distributions(data):
    figure, axes = plt.subplots(
        1,
        3,
        figsize=(18, 6),
        layout="constrained",
    )

    figure.suptitle(
        "Distribution of paired execution savings",
        fontsize=19,
        fontweight="bold",
        color=TEXT_COLOR,
    )

    for axis, comparison, color in zip(
        axes,
        COMPARISONS,
        PAIR_COLORS,
    ):
        first, second = comparison

        draw_savings_distribution(
            axis,
            data,
            first,
            second,
            color,
        )

    save_figure(
        figure,
        "strategy_savings_distributions",
    )

def draw_confidence_intervals(axis, pairwise):
    positions = np.arange(len(COMPARISONS))

    methods = (
        ("student", "Student's t", "#1D4ED8", -0.12),
        ("bootstrap", "Bootstrap", "#0F766E", 0.12),
    )

    for method, label, color, offset in methods:
        means = []
        lower_errors = []
        upper_errors = []

        for comparison in COMPARISONS:
            row = pairwise[comparison]

            mean = float(
                row["savings_dollars_mean"]
            )

            lower = float(
                row[f"{method}_95_lower"]
            )

            upper = float(
                row[f"{method}_95_upper"]
            )

            means.append(mean)
            lower_errors.append(mean - lower)
            upper_errors.append(upper - mean)

        axis.errorbar(
            means,
            positions + offset,
            xerr=[lower_errors, upper_errors],
            fmt="o",
            color=color,
            markersize=7,
            linewidth=2.5,
            capsize=6,
            capthick=1.8,
            label=label,
        )

    axis.axvline(
        0,
        color=REFERENCE_COLOR,
        linestyle="--",
        linewidth=1.4,
    )

    labels = [
        f"{first} − {second}"
        for first, second in COMPARISONS
    ]

    axis.set_yticks(positions, labels)
    axis.set_ylim(2.55, -0.55)

    axis.set_title(
        "95% confidence intervals for mean savings",
        pad=14,
    )

    axis.set_xlabel("Mean paired savings (USD)")

    axis.xaxis.set_major_formatter(
        StrMethodFormatter("${x:,.0f}")
    )

    axis.legend(
        loc="lower right",
        fontsize=9,
    )

    axis.margins(x=0.12)

    add_grid(axis, "x")


def plot_confidence_intervals(pairwise):
    figure, axis = plt.subplots(
        figsize=(12, 6.5),
        layout="constrained",
    )

    draw_confidence_intervals(axis, pairwise)

    save_figure(
        figure,
        "strategy_confidence_intervals",
    )

def draw_correlation_heatmap(axis, data):
    costs = np.vstack(
        strategy_arrays(data, "cost")
    )

    matrix = np.corrcoef(costs)

    image = axis.imshow(
        matrix,
        cmap="Blues",
        vmin=0.90,
        vmax=1.0,
        aspect="equal",
    )

    axis.set_xticks(
        range(len(STRATEGIES)),
        STRATEGIES,
    )

    axis.set_yticks(
        range(len(STRATEGIES)),
        STRATEGIES,
    )

    for row in range(len(STRATEGIES)):
        for column in range(len(STRATEGIES)):
            value = matrix[row, column]

            axis.text(
                column,
                row,
                f"{value:.4f}",
                ha="center",
                va="center",
                fontsize=13,
                fontweight="bold",
                color=(
                    "white"
                    if value > 0.96
                    else TEXT_COLOR
                ),
            )

    axis.set_title(
        "Execution cost correlations",
        pad=14,
    )

    colorbar = axis.figure.colorbar(
        image,
        ax=axis,
        shrink=0.85,
    )

    colorbar.set_label("Pearson correlation")


def plot_correlation_heatmap(data):
    figure, axis = plt.subplots(
        figsize=(8.5, 7),
        layout="constrained",
    )

    draw_correlation_heatmap(axis, data)

    save_figure(
        figure,
        "strategy_cost_correlations",
    )

def draw_child_orders(axis, data):
    maximum = max(
        int(data[strategy]["children"].max())
        for strategy in STRATEGIES
    )

    positions = np.arange(1, maximum + 1)

    width = 0.25

    for index, strategy in enumerate(STRATEGIES):
        children = data[strategy]["children"]

        counts = np.array([
            np.count_nonzero(children == position)
            for position in positions
        ])

        axis.bar(
            positions + (index - 1) * width,
            counts,
            width=width,
            color=COLORS[strategy],
            label=(
                f"{strategy} "
                f"(mean {children.mean():.2f})"
            ),
        )

    axis.set_xticks(positions)

    axis.set_title(
        "Child-order count distributions",
        pad=14,
    )

    axis.set_xlabel("Submitted child orders")
    axis.set_ylabel("Number of experiments")

    axis.yaxis.set_major_locator(
        MaxNLocator(integer=True)
    )

    axis.legend(
        loc="upper center",
        fontsize=9,
    )

    axis.margins(y=0.18)

    add_grid(axis)


def plot_child_orders(data):
    figure, axis = plt.subplots(
        figsize=(11, 6),
        layout="constrained",
    )

    draw_child_orders(axis, data)

    save_figure(
        figure,
        "strategy_child_orders",
    )

def draw_participation(axis, data):
    boxes = axis.boxplot(
        strategy_arrays(data, "participation"),
        tick_labels=STRATEGIES,
        patch_artist=True,
        showmeans=True,
        widths=0.55,
        medianprops={
            "color": "white",
            "linewidth": 2.2,
        },
        meanprops={
            "marker": "D",
            "markerfacecolor": "white",
            "markeredgecolor": TEXT_COLOR,
            "markersize": 7,
        },
        whiskerprops={
            "color": REFERENCE_COLOR,
            "linewidth": 1.4,
        },
        capprops={
            "color": REFERENCE_COLOR,
            "linewidth": 1.4,
        },
    )

    for box, strategy in zip(
        boxes["boxes"],
        STRATEGIES,
    ):
        box.set_facecolor(COLORS[strategy])
        box.set_edgecolor(COLORS[strategy])
        box.set_alpha(0.9)

    axis.axhline(
        0.10,
        color=COLORS["POV"],
        linestyle="--",
        linewidth=1.6,
        label="POV target (10%)",
    )

    axis.set_title(
        "Full-window realized external participation",
        pad=14,
    )

    axis.set_ylabel("Executed shares / external volume")

    axis.yaxis.set_major_formatter(
        PercentFormatter(1.0, decimals=1)
    )

    axis.legend(
        loc="upper right",
        fontsize=9,
    )

    axis.margins(y=0.20)

    add_grid(axis)


def plot_participation(data):
    figure, axis = plt.subplots(
        figsize=(10, 6.5),
        layout="constrained",
    )

    draw_participation(axis, data)

    save_figure(
        figure,
        "strategy_participation",
    )

def plot_dashboard(data, pairwise):
    figure, axes = plt.subplots(
        2,
        2,
        figsize=(19, 13),
        layout="constrained",
    )

    figure.suptitle(
        "RiskBook | Three-Strategy Execution Analysis",
        fontsize=23,
        fontweight="bold",
        color=TEXT_COLOR,
    )

    draw_cost_boxplot(
        axes[0, 0],
        data,
    )

    draw_cost_distributions(
        axes[0, 1],
        data,
    )

    draw_confidence_intervals(
        axes[1, 0],
        pairwise,
    )

    draw_child_orders(
        axes[1, 1],
        data,
    )

    for axis in axes.flat:
        axis.title.set_fontsize(15)

    save_figure(
        figure,
        "strategy_analysis_overview",
    )

def main():
    configure_style()

    data, pairwise = load_data()

    print("RiskBook | Three-Strategy Research Figures")
    print()

    plot_cost_boxplot(data)

    plot_cost_distributions(data)

    plot_paired_costs(data)

    plot_savings_distributions(data)

    plot_confidence_intervals(pairwise)

    plot_correlation_heatmap(data)

    plot_child_orders(data)

    plot_participation(data)

    plot_dashboard(data, pairwise)

    print()
    print("Generated nine research figures.")
    print("Exported PNG and SVG formats.")


if __name__ == "__main__":
    main()