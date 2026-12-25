"""Visualize execution strategy sensitivity to market activity."""

import csv
import math

import matplotlib.pyplot as plt
import numpy as np

from matplotlib.colors import Normalize, TwoSlopeNorm
from matplotlib.ticker import PercentFormatter, StrMethodFormatter

from plot_execution_results import (
    configure_style,
    save_figure,
)

from validate_strategy_market_activity import (
    ARRIVAL_RATES,
    DATA_DIRECTORY,
    EXECUTION_DURATIONS,
)


ANALYSIS_DIRECTORY = (
    DATA_DIRECTORY / "market_activity_analysis"
)

STRATEGIES = ("Immediate", "TWAP", "POV")

COMPARISONS = (
    ("Immediate", "TWAP"),
    ("Immediate", "POV"),
    ("TWAP", "POV"),
)

COLORS = {
    "Immediate": "#475569",
    "TWAP": "#0f766e",
    "POV": "#1d4ed8",
}

MARKERS = {
    "Immediate": "s",
    "TWAP": "D",
    "POV": "o",
}

RATE_COLORS = {
    10: "#7c3aed",
    25: "#1d4ed8",
    50: "#0891b2",
    100: "#0f766e",
    200: "#b45309",
}

TEXT_COLOR = "#0f172a"
REFERENCE_COLOR = "#64748b"
GRID_COLOR = "#cbd5e1"
MISSING_COLOR = "#e2e8f0"

PREFIX = "strategy_market_activity"


def read_csv(filename):
    path = ANALYSIS_DIRECTORY / filename

    with path.open(
        encoding="utf-8",
        newline="",
    ) as file:
        return list(csv.DictReader(file))


def number(row, field):
    value = row[field]

    if value == "":
        return np.nan

    result = float(value)

    if not math.isfinite(result):
        raise ValueError(
            f"Invalid numerical value in {field}"
        )

    return result


def load_data():
    strategies = read_csv("strategy_summary.csv")

    comparisons = read_csv("pairwise_summary.csv")

    configurations = read_csv(
        "configuration_summary.csv"
    )

    diagnostics = read_csv(
        "pov_capacity_diagnostics.csv"
    )

    expected = {
        (rate, duration)
        for rate in ARRIVAL_RATES
        for duration in EXECUTION_DURATIONS
    }

    if len(strategies) != 75:
        raise ValueError("Expected 75 strategy summaries")

    if len(comparisons) != 75:
        raise ValueError("Expected 75 pairwise summaries")

    if len(configurations) != 25:
        raise ValueError("Expected 25 configurations")

    if len(diagnostics) != 2500:
        raise ValueError("Expected 2500 POV diagnostics")

    strategy_data = {}

    for row in strategies:
        key = (
            row["strategy"],
            int(row["arrival_rate"]),
            int(row["execution_seconds"]),
        )

        if key in strategy_data:
            raise ValueError(
                f"Duplicate strategy summary: {key}"
            )

        strategy_data[key] = row

    comparison_data = {}

    for row in comparisons:
        key = (
            row["baseline"],
            row["alternative"],
            int(row["arrival_rate"]),
            int(row["execution_seconds"]),
        )

        if key in comparison_data:
            raise ValueError(
                f"Duplicate comparison: {key}"
            )

        comparison_data[key] = row

    configuration_data = {}

    for row in configurations:
        key = (
            int(row["arrival_rate"]),
            int(row["execution_seconds"]),
        )

        if key in configuration_data:
            raise ValueError(
                f"Duplicate configuration: {key}"
            )

        configuration_data[key] = row

    expected_strategies = {
        (strategy, rate, duration)
        for strategy in STRATEGIES
        for rate, duration in expected
    }

    expected_comparisons = {
        (first, second, rate, duration)
        for first, second in COMPARISONS
        for rate, duration in expected
    }

    if set(strategy_data) != expected_strategies:
        raise ValueError("Incomplete strategy coverage")

    if set(comparison_data) != expected_comparisons:
        raise ValueError("Incomplete comparison coverage")

    if set(configuration_data) != expected:
        raise ValueError("Incomplete configuration coverage")

    return {
        "strategies": strategy_data,
        "comparisons": comparison_data,
        "configurations": configuration_data,
        "diagnostics": diagnostics,
    }


def strategy_matrix(data, strategy, field):
    return np.array([
        [
            number(
                data["strategies"][
                    (strategy, rate, duration)
                ],
                field,
            )
            for duration in EXECUTION_DURATIONS
        ]
        for rate in ARRIVAL_RATES
    ])


def comparison_matrix(data, first, second, field):
    return np.array([
        [
            number(
                data["comparisons"][
                    (first, second, rate, duration)
                ],
                field,
            )
            for duration in EXECUTION_DURATIONS
        ]
        for rate in ARRIVAL_RATES
    ])


def annotation_color(cmap, norm, value):
    red, green, blue, _ = cmap(norm(value))

    brightness = (
        0.299 * red
        + 0.587 * green
        + 0.114 * blue
    )

    return "white" if brightness < 0.52 else TEXT_COLOR


def draw_heatmap(
    ax,
    matrix,
    title,
    cmap_name,
    norm,
    formatter,
    font_size=11,
):
    cmap = plt.get_cmap(cmap_name).copy()
    cmap.set_bad(MISSING_COLOR)

    image = ax.imshow(
        np.ma.masked_invalid(matrix),
        cmap=cmap,
        norm=norm,
        aspect="auto",
        interpolation="nearest",
    )

    ax.set_title(
        title,
        fontsize=16,
        pad=14,
        fontweight="bold",
    )

    ax.set_xticks(
        range(len(EXECUTION_DURATIONS)),
        labels=[
            str(duration)
            for duration in EXECUTION_DURATIONS
        ],
    )

    ax.set_yticks(
        range(len(ARRIVAL_RATES)),
        labels=[
            str(rate)
            for rate in ARRIVAL_RATES
        ],
    )

    ax.set_xlabel("Execution duration (seconds)")
    ax.set_ylabel("Arrival rate (events/sec)")

    ax.set_xticks(
        np.arange(-0.5, matrix.shape[1], 1),
        minor=True,
    )

    ax.set_yticks(
        np.arange(-0.5, matrix.shape[0], 1),
        minor=True,
    )

    ax.grid(
        which="minor",
        color="white",
        linewidth=2,
    )

    ax.tick_params(
        which="both",
        length=0,
        pad=7,
    )

    for spine in ax.spines.values():
        spine.set_visible(False)

    for i in range(matrix.shape[0]):
        for j in range(matrix.shape[1]):
            value = matrix[i, j]

            if np.isnan(value):
                label = "N/A"
                color = REFERENCE_COLOR
            else:
                label = formatter(value)
                color = annotation_color(
                    cmap,
                    norm,
                    value,
                )

            ax.text(
                j,
                i,
                label,
                ha="center",
                va="center",
                fontsize=font_size,
                fontweight="bold",
                color=color,
            )

    return image


def save_strategy_heatmaps(
    data,
    field,
    title,
    filename,
    cmap_name,
    norm,
    formatter,
    colorbar_label,
    subtitle,
    percentage=False,
):
    figure, axes = plt.subplots(
        1,
        3,
        figsize=(19, 6.3),
    )

    figure.subplots_adjust(
        left=0.055,
        right=0.915,
        bottom=0.18,
        top=0.77,
        wspace=0.30,
    )

    figure.suptitle(
        title,
        fontsize=22,
        fontweight="bold",
        color=TEXT_COLOR,
        y=0.98,
    )

    figure.text(
        0.5,
        0.875,
        subtitle,
        ha="center",
        fontsize=12,
        color=REFERENCE_COLOR,
    )

    for ax, strategy in zip(axes, STRATEGIES):
        matrix = strategy_matrix(
            data,
            strategy,
            field,
        )

        image = draw_heatmap(
            ax,
            matrix,
            strategy,
            cmap_name,
            norm,
            formatter,
        )

    colorbar_ax = figure.add_axes(
        [0.935, 0.18, 0.012, 0.59]
    )

    colorbar = figure.colorbar(
        image,
        cax=colorbar_ax,
    )

    colorbar.set_label(colorbar_label)

    if percentage:
        colorbar.ax.yaxis.set_major_formatter(
            PercentFormatter(1)
        )

    elif field == "mean_unfilled_quantity":
        colorbar.ax.yaxis.set_major_formatter(
            StrMethodFormatter("{x:,.0f}")
        )

    save_figure(
        figure,
        f"{PREFIX}_{filename}",
    )


def plot_completion(data):
    save_strategy_heatmaps(
        data,
        "completion_rate",
        "Parent order completion probability",
        "completion",
        "YlGnBu",
        Normalize(0, 1),
        lambda value: f"{value:.0%}",
        "Completion probability",
        "100 matched experiments per configuration",
        percentage=True,
    )


def plot_cost(data):
    save_strategy_heatmaps(
        data,
        "mean_cost_bps",
        "Mean execution cost among completed orders",
        "cost",
        "Blues",
        Normalize(3, 7),
        lambda value: f"{value:.2f}",
        "Execution cost (bps)",
        "Lower values indicate cheaper execution. "
        "N/A indicates zero completed orders.",
    )


def plot_fill_rate(data):
    save_strategy_heatmaps(
        data,
        "mean_fill_rate",
        "Mean execution fill rate",
        "fill_rate",
        "YlGnBu",
        Normalize(0, 1),
        lambda value: f"{value:.1%}",
        "Fraction of shares executed",
        "All parent orders contribute, including partial fills.",
        percentage=True,
    )


def plot_unfilled(data):
    save_strategy_heatmaps(
        data,
        "mean_unfilled_quantity",
        "Mean unfilled parent order quantity",
        "unfilled",
        "OrRd",
        Normalize(0, 10000),
        lambda value: f"{value:,.0f}",
        "Unfilled shares",
        "Each parent order contains 10,000 shares.",
    )


def plot_paired_savings(data):
    figure, axes = plt.subplots(
        1,
        3,
        figsize=(19, 6.3),
    )

    figure.subplots_adjust(
        left=0.055,
        right=0.915,
        bottom=0.18,
        top=0.77,
        wspace=0.30,
    )

    figure.suptitle(
        "Paired execution cost savings",
        fontsize=22,
        fontweight="bold",
        color=TEXT_COLOR,
        y=0.98,
    )

    figure.text(
        0.5,
        0.875,
        "Positive values favor the second strategy. "
        "N/A indicates no jointly completed orders.",
        ha="center",
        fontsize=12,
        color=REFERENCE_COLOR,
    )

    norm = TwoSlopeNorm(
        vmin=-3,
        vcenter=0,
        vmax=3,
    )

    for ax, (first, second) in zip(
        axes,
        COMPARISONS,
    ):
        matrix = comparison_matrix(
            data,
            first,
            second,
            "mean_savings_bps",
        )

        image = draw_heatmap(
            ax,
            matrix,
            f"{first} minus {second}",
            "RdBu",
            norm,
            lambda value: f"{value:+.2f}",
        )

    colorbar_ax = figure.add_axes(
        [0.935, 0.18, 0.012, 0.59]
    )

    colorbar = figure.colorbar(
        image,
        cax=colorbar_ax,
    )

    colorbar.set_label("Mean paired savings (bps)")

    save_figure(
        figure,
        f"{PREFIX}_paired_savings",
    )


def style_axis(ax):
    ax.set_axisbelow(True)

    ax.grid(
        axis="y",
        linestyle="--",
        linewidth=0.8,
        alpha=0.65,
        color=GRID_COLOR,
    )


def draw_capacity(ax, data):
    rows = data["diagnostics"]

    volume = np.array([
        int(row["external_traded_volume"])
        for row in rows
    ])

    executed = np.array([
        int(row["executed_quantity"])
        for row in rows
    ])

    required = {
        int(row["required_external_volume"])
        for row in rows
    }

    if required != {100000}:
        raise ValueError(
            "Unexpected POV volume requirement"
        )

    theoretical_volume = np.linspace(
        0,
        volume.max() * 1.03,
        1000,
    )

    theoretical_capacity = np.minimum(
        10000,
        np.floor(theoretical_volume * 0.10),
    )

    ax.plot(
        theoretical_volume,
        theoretical_capacity,
        color=REFERENCE_COLOR,
        linewidth=2.5,
        linestyle="--",
        label="Theoretical capacity",
        zorder=2,
    )

    ax.scatter(
        volume,
        executed,
        color=COLORS["POV"],
        alpha=0.35,
        s=18,
        edgecolors="none",
        label="Observed execution",
        zorder=3,
    )

    ax.axvline(
        100000,
        color=COLORS["TWAP"],
        linestyle="--",
        linewidth=2,
        label="100,000-share requirement",
    )

    ax.set_xlabel("External traded volume (shares)")
    ax.set_ylabel("Executed quantity (shares)")

    ax.set_ylim(-300, 11200)
    ax.set_xlim(left=0)

    ax.xaxis.set_major_formatter(
        StrMethodFormatter("{x:,.0f}")
    )

    ax.yaxis.set_major_formatter(
        StrMethodFormatter("{x:,.0f}")
    )

    style_axis(ax)

    ax.legend(
        loc="lower right",
        bbox_to_anchor=(0.985, 0.045),
        fontsize=10,
        frameon=True,
        fancybox=True,
        framealpha=1.0,
        facecolor="white",
        edgecolor=GRID_COLOR,
        borderpad=0.8,
    )

def plot_capacity(data):
    figure, ax = plt.subplots(
        figsize=(13, 7.4),
    )

    draw_capacity(ax, data)

    ax.set_title(
        "POV execution capacity and external trading volume",
        pad=20,
    )

    diagnostics = data["diagnostics"]

    reached = sum(
        int(row["capacity_reached"])
        for row in diagnostics
    )

    mismatches = sum(
        int(row["classification_mismatch"])
        for row in diagnostics
    )

    ax.text(
        0.97,
        0.55,
        f"{reached:,}/{len(diagnostics):,} "
        "observations reached capacity\n"
        f"{mismatches:,} completion classification mismatches",
        transform=ax.transAxes,
        ha="right",
        va="center",
        color=TEXT_COLOR,
        fontsize=11,
        bbox={
            "boxstyle": "round,pad=0.5",
            "facecolor": "white",
            "edgecolor": GRID_COLOR,
        },
    )

    figure.tight_layout()

    save_figure(
        figure,
        f"{PREFIX}_capacity",
    )


def draw_event_count(ax, data, strategy):
    for rate in ARRIVAL_RATES:
        x = []
        y = []

        for duration in EXECUTION_DURATIONS:
            row = data["strategies"][
                (strategy, rate, duration)
            ]

            x.append(rate * duration)
            y.append(number(row, "mean_fill_rate"))

        ax.plot(
            x,
            y,
            color=RATE_COLORS[rate],
            marker="o",
            linewidth=2,
            markersize=7,
            markeredgecolor="white",
            label=f"{rate} events/sec",
        )

    ax.set_xscale("log")

    ax.set_xticks(
        [150, 600, 1500, 6000, 12000, 48000],
        labels=[
            "150",
            "600",
            "1.5k",
            "6k",
            "12k",
            "48k",
        ],
    )

    ax.tick_params(
        axis="x",
        labelrotation=30,
    )

    ax.set_ylim(-0.04, 1.08)

    ax.yaxis.set_major_formatter(
        PercentFormatter(1)
    )

    ax.set_xlabel("Expected background events")
    ax.set_ylabel("Mean fill rate")

    ax.set_title(
        strategy,
        fontsize=16,
        pad=14,
    )

    style_axis(ax)


def plot_event_count(data):
    figure, axes = plt.subplots(
        1,
        3,
        figsize=(19, 6.5),
    )

    for ax, strategy in zip(axes, STRATEGIES):
        draw_event_count(
            ax,
            data,
            strategy,
        )

    handles, labels = (
        axes[0].get_legend_handles_labels()
    )

    figure.legend(
        handles,
        labels,
        loc="upper center",
        bbox_to_anchor=(0.5, 0.91),
        ncol=5,
        fontsize=11,
    )

    figure.suptitle(
        "Execution fill rate by expected market activity",
        fontsize=22,
        fontweight="bold",
        color=TEXT_COLOR,
        y=0.99,
    )

    figure.text(
        0.5,
        0.035,
        "Expected events equal arrival rate multiplied "
        "by execution duration. "
        "Overlapping curves indicate similar fill rates.",
        ha="center",
        fontsize=11,
        color=REFERENCE_COLOR,
    )

    figure.tight_layout(
        rect=(0, 0.085, 1, 0.875),
        w_pad=2.0,
    )

    save_figure(
        figure,
        f"{PREFIX}_expected_events",
    )


def draw_duration_cost(ax, data, strategy):
    for rate in ARRIVAL_RATES:
        rows = [
            data["strategies"][
                (strategy, rate, duration)
            ]
            for duration in EXECUTION_DURATIONS
        ]

        means = np.array([
            number(row, "mean_cost_bps")
            for row in rows
        ])

        lower = np.array([
            number(row, "bps_student_95_lower")
            for row in rows
        ])

        upper = np.array([
            number(row, "bps_student_95_upper")
            for row in rows
        ])

        if np.isnan(means).all():
            continue

        x = np.arange(len(EXECUTION_DURATIONS))

        ax.errorbar(
            x,
            means,
            yerr=np.vstack([
                np.maximum(0, means - lower),
                np.maximum(0, upper - means),
            ]),
            color=RATE_COLORS[rate],
            marker="o",
            markersize=7,
            markeredgecolor="white",
            linewidth=2,
            elinewidth=1.3,
            capsize=4,
            label=f"{rate} events/sec",
        )

    ax.set_xticks(
        range(len(EXECUTION_DURATIONS)),
        labels=[
            str(duration)
            for duration in EXECUTION_DURATIONS
        ],
    )

    ax.set_xlim(-0.25, 4.25)

    ax.set_xlabel("Execution duration (seconds)")
    ax.set_ylabel("Mean execution cost (bps)")

    ax.set_title(
        strategy,
        fontsize=16,
        pad=14,
    )

    style_axis(ax)


def plot_duration(data):
    figure, axes = plt.subplots(
        1,
        3,
        figsize=(19, 6.8),
        sharey=True,
    )

    for ax, strategy in zip(axes, STRATEGIES):
        draw_duration_cost(
            ax,
            data,
            strategy,
        )

    legend_items = {}

    for ax in axes:
        handles, labels = (
            ax.get_legend_handles_labels()
        )

        legend_items.update(zip(labels, handles))

    labels = [
        f"{rate} events/sec"
        for rate in ARRIVAL_RATES
        if f"{rate} events/sec" in legend_items
    ]

    figure.legend(
        [legend_items[label] for label in labels],
        labels,
        loc="upper center",
        bbox_to_anchor=(0.5, 0.905),
        ncol=5,
        fontsize=11,
    )

    figure.suptitle(
        "Execution cost sensitivity to execution duration",
        fontsize=22,
        fontweight="bold",
        color=TEXT_COLOR,
        y=0.99,
    )

    figure.text(
        0.5,
        0.045,
        "Error bars show 95% Student's t intervals. "
        "Costs are conditional on completion. "
        "Missing points indicate zero completed orders.",
        ha="center",
        fontsize=11,
        color=REFERENCE_COLOR,
    )

    figure.tight_layout(
        rect=(0, 0.09, 1, 0.875),
        w_pad=2.0,
    )

    save_figure(
        figure,
        f"{PREFIX}_duration",
    )


def plot_overview(data):
    figure, axes = plt.subplots(
        2,
        2,
        figsize=(16, 11),
    )

    figure.suptitle(
        "RiskBook | Market Activity Sensitivity Analysis",
        fontsize=23,
        fontweight="bold",
        color=TEXT_COLOR,
        y=0.98,
    )

    figure.subplots_adjust(
        left=0.075,
        right=0.975,
        bottom=0.095,
        top=0.89,
        wspace=0.25,
        hspace=0.42,
    )

    for ax, strategy in zip(
        axes.flat,
        STRATEGIES,
    ):
        matrix = strategy_matrix(
            data,
            strategy,
            "completion_rate",
        )

        draw_heatmap(
            ax,
            matrix,
            f"{strategy} completion probability",
            "YlGnBu",
            Normalize(0, 1),
            lambda value: f"{value:.0%}",
            font_size=12,
        )

    savings = comparison_matrix(
        data,
        "Immediate",
        "TWAP",
        "mean_savings_bps",
    )

    draw_heatmap(
        axes[1, 1],
        savings,
        "Immediate minus TWAP cost (bps)",
        "RdBu",
        TwoSlopeNorm(
            vmin=-3,
            vcenter=0,
            vmax=3,
        ),
        lambda value: f"{value:+.2f}",
        font_size=12,
    )

    figure.text(
        0.5,
        0.025,
        "100 matched experiments per configuration. "
        "Positive savings favor TWAP. "
        "N/A indicates no comparable completed orders.",
        ha="center",
        fontsize=11,
        color=REFERENCE_COLOR,
    )

    save_figure(
        figure,
        f"{PREFIX}_overview",
    )


def main():
    configure_style()

    data = load_data()

    plots = (
        plot_completion,
        plot_cost,
        plot_fill_rate,
        plot_unfilled,
        plot_paired_savings,
        plot_capacity,
        plot_event_count,
        plot_duration,
        plot_overview,
    )

    print("=== Market Activity Visualization ===")

    for plot in plots:
        print(f"Generating {plot.__name__}")
        plot(data)

    print()
    print(f"Generated {len(plots)} figures.")
    print(f"Exported {len(plots) * 2} figure files.")
    print("Market activity visualization completed.")


if __name__ == "__main__":
    main()