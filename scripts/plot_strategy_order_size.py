import csv

import matplotlib.pyplot as plt
import numpy as np

from matplotlib.ticker import (
    FuncFormatter,
    NullLocator,
    PercentFormatter,
)

from analyze_strategy_order_size import (
    OUTPUT_DIRECTORY,
    STRATEGIES,
)

from analyze_strategy_participation import COMPARISONS

from plot_execution_results import (
    configure_style,
    save_figure,
)

from validate_strategy_order_size import (
    EXPECTED_QUANTITIES,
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

TEXT_COLOR = "#0f172a"
REFERENCE_COLOR = "#64748b"
GRID_COLOR = "#cbd5e1"
PURPLE = "#7c3aed"

QUANTITIES = np.asarray(
    EXPECTED_QUANTITIES,
    dtype=float,
)

QUANTITY_LABELS = [
    "100",
    "250",
    "500",
    "1k",
    "2.5k",
    "5k",
    "10k",
    "25k",
    "50k",
]


def read_csv(filename):
    path = OUTPUT_DIRECTORY / filename

    with path.open(
        encoding="utf-8",
        newline="",
    ) as file:
        return list(csv.DictReader(file))


def numeric(rows, field):
    return np.asarray(
        [
            float(row[field])
            if row[field] != ""
            else np.nan
            for row in rows
        ],
        dtype=float,
    )


def load_data():
    strategy_rows = read_csv("strategy_summary.csv")

    comparison_rows = read_csv("pairwise_summary.csv")

    strategies = {}

    for strategy in STRATEGIES:
        rows = sorted(
            [
                row for row in strategy_rows
                if row["strategy"] == strategy
            ],
            key=lambda row: int(row["parent_quantity"]),
        )

        quantities = tuple(
            int(row["parent_quantity"])
            for row in rows
        )

        if quantities != EXPECTED_QUANTITIES:
            raise ValueError(
                f"Invalid quantity coverage for {strategy}"
            )

        strategies[strategy] = rows

    comparisons = {}

    for first, second in COMPARISONS:
        rows = sorted(
            [
                row for row in comparison_rows
                if row["baseline"] == first
                and row["alternative"] == second
            ],
            key=lambda row: int(row["parent_quantity"]),
        )

        quantities = tuple(
            int(row["parent_quantity"])
            for row in rows
        )

        if quantities != EXPECTED_QUANTITIES:
            raise ValueError(
                f"Invalid coverage for {first} vs {second}"
            )

        comparisons[(first, second)] = rows

    if len(strategy_rows) != 27:
        raise ValueError("Unexpected strategy summary count")

    if len(comparison_rows) != 27:
        raise ValueError("Unexpected comparison summary count")

    return {
        "strategies": strategies,
        "comparisons": comparisons,
    }


def style_axis(ax, title, ylabel):
    ax.set_title(
        title,
        fontweight="bold",
        color=TEXT_COLOR,
        pad=14,
    )

    ax.set_ylabel(ylabel)

    ax.set_axisbelow(True)

    ax.grid(
        axis="y",
        linestyle="--",
        linewidth=0.8,
        alpha=0.55,
        color=GRID_COLOR,
    )

    ax.spines["top"].set_visible(False)
    ax.spines["right"].set_visible(False)


def quantity_axis(ax, compact=False):
    ax.set_xscale("log")

    ax.set_xticks(QUANTITIES)

    ax.set_xticklabels(
        QUANTITY_LABELS,
        rotation=30 if compact else 0,
    )

    ax.xaxis.set_minor_locator(NullLocator())

    ax.set_xlim(75, 68000)

    ax.set_xlabel("Parent order quantity (shares)")


def add_note(ax, text, x=0.02, y=0.97):
    ax.text(
        x,
        y,
        text,
        transform=ax.transAxes,
        ha="left",
        va="top",
        fontsize=9,
        color=REFERENCE_COLOR,
        bbox={
            "facecolor": "white",
            "edgecolor": "none",
            "alpha": 0.92,
            "pad": 3,
        },
        zorder=10,
    )


def strategy_line(ax, strategy, values):
    ax.plot(
        QUANTITIES,
        values,
        color=COLORS[strategy],
        marker=MARKERS[strategy],
        markersize=7,
        markeredgecolor="white",
        markeredgewidth=1,
        linewidth=2.3,
        label=strategy,
    )


def interval_errors(values, lower, upper):
    return np.vstack(
        (
            np.maximum(values - lower, 0),
            np.maximum(upper - values, 0),
        )
    )


def plot_cost_scaling(ax, data, compact=False):
    style_axis(
        ax,
        "Execution cost scaling",
        "Mean completed-order cost (bps)",
    )

    quantity_axis(ax, compact)

    for strategy in STRATEGIES:
        rows = data["strategies"][strategy]

        means = numeric(rows, "mean_cost_bps")
        lower = numeric(rows, "bps_student_95_lower")
        upper = numeric(rows, "bps_student_95_upper")

        ax.fill_between(
            QUANTITIES,
            lower,
            upper,
            color=COLORS[strategy],
            alpha=0.12,
            linewidth=0,
        )

        strategy_line(ax, strategy, means)

    ax.legend(loc="upper left")

    ax.set_ylim(bottom=0)

    if not compact:
        add_note(
            ax,
            "Shading shows 95% Student's t intervals\n"
            "Only fully executed orders contribute to cost",
            x=0.02,
            y=0.73,
        )


def plot_completion(ax, data, compact=False):
    style_axis(
        ax,
        "Parent order completion probability",
        "Fully completed parent orders",
    )

    quantity_axis(ax, compact)

    offsets = {
        "Immediate": 0.955,
        "TWAP": 1.0,
        "POV": 1.047,
    }

    for strategy in STRATEGIES:
        rows = data["strategies"][strategy]

        means = numeric(rows, "completion_rate")

        lower = numeric(
            rows,
            "completion_wilson_lower",
        )

        upper = numeric(
            rows,
            "completion_wilson_upper",
        )

        ax.errorbar(
            QUANTITIES * offsets[strategy],
            means,
            yerr=interval_errors(
                means,
                lower,
                upper,
            ),
            color=COLORS[strategy],
            marker=MARKERS[strategy],
            markeredgecolor="white",
            markeredgewidth=0.8,
            markersize=6.5,
            capsize=4,
            elinewidth=1.2,
            linewidth=2,
            label=strategy,
        )

    ax.set_ylim(-0.05, 1.12)

    ax.yaxis.set_major_formatter(
        PercentFormatter(1.0)
    )

    ax.legend(loc="center left")

    if not compact:
        add_note(
            ax,
            "95% Wilson intervals\n"
            "Markers slightly offset for visibility",
            x=0.02,
            y=0.31,
        )


def plot_fill_rate(ax, data, compact=False):
    style_axis(
        ax,
        "Mean execution fill rate",
        "Mean fraction of shares executed",
    )

    quantity_axis(ax, compact)

    for strategy in STRATEGIES:
        rows = data["strategies"][strategy]

        strategy_line(
            ax,
            strategy,
            numeric(rows, "mean_fill_rate"),
        )

    ax.set_ylim(0, 1.12)

    ax.yaxis.set_major_formatter(
        PercentFormatter(1.0)
    )

    ax.legend(loc="lower left")

    if not compact:
        add_note(
            ax,
            "Overlapping lines indicate equal fill rates",
            x=0.02,
            y=0.77,
        )


def plot_child_orders(ax, data, compact=False):
    style_axis(
        ax,
        "Execution fragmentation by order size",
        "Mean submitted child orders",
    )

    quantity_axis(ax, compact)

    for strategy in STRATEGIES:
        rows = data["strategies"][strategy]

        strategy_line(
            ax,
            strategy,
            numeric(rows, "mean_child_orders"),
        )

    ax.set_ylim(0, 14.5)

    ax.set_yticks(
        np.arange(0, 15, 2)
    )

    ax.legend(
        loc="upper center",
        ncol=3,
    )


def plot_participation(ax, data, compact=False):
    style_axis(
        ax,
        "Realized external participation by order size",
        "Mean executed shares / external volume",
    )

    quantity_axis(ax, compact)

    for strategy in STRATEGIES:
        rows = data["strategies"][strategy]

        strategy_line(
            ax,
            strategy,
            numeric(
                rows,
                "mean_realized_participation",
            ),
        )

    ax.axhline(
        0.10,
        color=REFERENCE_COLOR,
        linestyle="--",
        linewidth=1.5,
        label="POV target (10%)",
    )

    ax.yaxis.set_major_formatter(
        PercentFormatter(1.0)
    )

    ax.set_ylim(bottom=0)

    ax.legend(loc="upper left")

    if not compact:
        add_note(
            ax,
            "Participation is nearly identical through 10,000 shares\n"
            "POV approaches its 10% constraint at larger sizes",
            x=0.02,
            y=0.69,
        )

def plot_unfilled(ax, data, compact=False):
    style_axis(
        ax,
        "Unfilled quantity by parent order size",
        "Mean unfilled shares",
    )

    quantity_axis(ax, compact)

    maximum = 0.0

    for strategy in STRATEGIES:
        rows = data["strategies"][strategy]

        values = numeric(
            rows,
            "mean_unfilled_quantity",
        )

        strategy_line(ax, strategy, values)

        maximum = max(
            maximum,
            float(np.nanmax(values)),
        )

        for quantity, value in zip(
            QUANTITIES,
            values,
        ):
            if not np.isfinite(value) or value <= 0:
                continue

            ax.annotate(
                f"{value:,.0f}",
                xy=(quantity, value),
                xytext=(-10, 12),
                textcoords="offset points",
                ha="right",
                va="bottom",
                fontsize=10,
                fontweight="bold",
                color=COLORS[strategy],
                bbox={
                    "facecolor": "white",
                    "edgecolor": "none",
                    "alpha": 0.92,
                    "pad": 2,
                },
            )

    ax.yaxis.set_major_formatter(
        FuncFormatter(
            lambda value, position: f"{value:,.0f}"
        )
    )

    ax.legend(loc="upper left")

    ax.set_ylim(
        -maximum * 0.04,
        maximum * 1.14,
    )

    if not compact:
        add_note(
            ax,
            "All three strategies fully execute orders "
            "through 10,000 shares\n"
            "TWAP completes every tested parent quantity",
            x=0.02,
            y=0.75,
        )


def draw_savings(
    ax,
    rows,
    title,
    color,
    compact=False,
):
    style_axis(
        ax,
        title,
        "Mean paired savings (bps)",
    )

    quantity_axis(ax, compact)

    means = numeric(rows, "mean_savings_bps")

    lower = numeric(
        rows,
        "student_bps_95_lower",
    )

    upper = numeric(
        rows,
        "student_bps_95_upper",
    )

    valid = np.isfinite(means)

    ax.axhline(
        0,
        color=REFERENCE_COLOR,
        linestyle="--",
        linewidth=1.5,
        label="Equal cost",
    )

    ax.errorbar(
        QUANTITIES[valid],
        means[valid],
        yerr=interval_errors(
            means[valid],
            lower[valid],
            upper[valid],
        ),
        color=color,
        marker="o",
        markersize=6.5,
        markeredgecolor="white",
        markeredgewidth=0.8,
        linewidth=2,
        elinewidth=1.25,
        capsize=4,
        label="95% Student's t interval",
    )

    for quantity in QUANTITIES[~valid]:
        ax.text(
            quantity,
            0.07,
            "N/A",
            transform=ax.get_xaxis_transform(),
            ha="center",
            va="bottom",
            fontsize=8,
            fontweight="bold",
            color=REFERENCE_COLOR,
        )

    ax.margins(y=0.18)

    ax.legend(
        loc="best",
        fontsize=8 if compact else 10,
    )


def plot_paired_savings(data):
    figure, axes = plt.subplots(
        1,
        3,
        figsize=(19, 6.5),
        constrained_layout=True,
    )

    figure.suptitle(
        "Paired execution savings across parent order sizes",
        fontsize=20,
        fontweight="bold",
        color=TEXT_COLOR,
    )

    colors = (
        COLORS["TWAP"],
        COLORS["POV"],
        PURPLE,
    )

    for ax, comparison, color in zip(
        axes,
        COMPARISONS,
        colors,
    ):
        first, second = comparison

        rows = data["comparisons"][comparison]

        draw_savings(
            ax,
            rows,
            f"{first} minus {second}",
            color,
            compact=True,
        )

        ax.title.set_fontsize(14)

    save_figure(
        figure,
        "strategy_order_size_paired_savings",
    )

    plt.close(figure)


def plot_crossover(ax, data, compact=False):
    rows = data["comparisons"][
        ("Immediate", "POV")
    ]

    style_axis(
        ax,
        "Immediate versus POV execution cost",
        "Immediate cost minus POV cost (bps)",
    )

    quantity_axis(ax, compact)

    means = numeric(
        rows,
        "mean_savings_bps",
    )

    lower = numeric(
        rows,
        "student_bps_95_lower",
    )

    upper = numeric(
        rows,
        "student_bps_95_upper",
    )

    valid = np.isfinite(means)

    ax.axhline(
        0,
        color=REFERENCE_COLOR,
        linewidth=1.5,
        linestyle="--",
        label="Equal execution cost",
    )

    ax.errorbar(
        QUANTITIES[valid],
        means[valid],
        yerr=interval_errors(
            means[valid],
            lower[valid],
            upper[valid],
        ),
        color=COLORS["POV"],
        marker="o",
        markersize=7,
        markeredgecolor="white",
        markeredgewidth=1,
        linewidth=2.3,
        capsize=5,
        elinewidth=1.4,
        label="95% Student's t interval",
    )

    supported = np.flatnonzero(
        valid & (lower > 0)
    )

    if len(supported):
        index = supported[0]

        quantity = QUANTITIES[index]

        ax.scatter(
            quantity,
            means[index],
            s=130,
            facecolors="none",
            edgecolors=COLORS["TWAP"],
            linewidths=2,
            zorder=6,
        )

        ax.annotate(
            f"{quantity:,.0f} shares\n"
            "First tested size with a 95% CI above zero",
            xy=(quantity, means[index]),
            xytext=(0.08, 0.68),
            textcoords="axes fraction",
            fontsize=9 if compact else 11,
            color=TEXT_COLOR,
            fontweight="bold",
            arrowprops={
                "arrowstyle": "->",
                "color": COLORS["TWAP"],
                "linewidth": 1.4,
            },
            bbox={
                "facecolor": "white",
                "edgecolor": GRID_COLOR,
                "boxstyle": "round,pad=0.4",
            },
        )

    for quantity in QUANTITIES[~valid]:
        ax.text(
            quantity,
            0.10,
            "N/A",
            transform=ax.get_xaxis_transform(),
            ha="center",
            fontsize=9,
            fontweight="bold",
            color=REFERENCE_COLOR,
        )

    ax.margins(y=0.20)

    ax.legend(
        loc="upper left",
        fontsize=8 if compact else 10,
    )

    if not compact:
        add_note(
            ax,
            "Positive savings favor POV\n"
            "Negative savings favor Immediate",
            x=0.53,
            y=0.19,
        )


def plot_cost_completion(data):
    figure, axes = plt.subplots(
        2,
        1,
        figsize=(14, 8),
        constrained_layout=True,
    )

    figure.suptitle(
        "Execution cost and completion by parent order size",
        fontsize=21,
        fontweight="bold",
        color=TEXT_COLOR,
    )

    costs = np.asarray(
        [
            numeric(
                data["strategies"][strategy],
                "mean_cost_bps",
            )
            for strategy in STRATEGIES
        ],
        dtype=float,
    )

    completion = np.asarray(
        [
            numeric(
                data["strategies"][strategy],
                "completion_rate",
            )
            for strategy in STRATEGIES
        ],
        dtype=float,
    )

    cost_cmap = plt.get_cmap("Blues").copy()

    cost_cmap.set_bad("#e2e8f0")

    completion_cmap = plt.get_cmap(
        "YlGnBu"
    ).copy()

    cost_limit = float(
        np.ceil(np.nanmax(costs))
    )

    configurations = (
        (
            axes[0],
            costs,
            cost_cmap,
            0,
            cost_limit,
            "Mean execution cost among completed orders",
            "Execution cost (bps)",
            False,
        ),
        (
            axes[1],
            completion,
            completion_cmap,
            0,
            1,
            "Observed parent order completion probability",
            "Completion probability",
            True,
        ),
    )

    for (
        ax,
        values,
        cmap,
        minimum,
        maximum,
        title,
        colorbar_label,
        is_probability,
    ) in configurations:
        ax.grid(False)

        image = ax.imshow(
            np.ma.masked_invalid(values),
            cmap=cmap,
            vmin=minimum,
            vmax=maximum,
            aspect="auto",
            interpolation="nearest",
        )

        ax.set_title(
            title,
            fontsize=15,
            fontweight="bold",
            color=TEXT_COLOR,
            pad=12,
        )

        ax.set_xticks(
            np.arange(len(QUANTITIES)),
            labels=QUANTITY_LABELS,
        )

        ax.set_yticks(
            np.arange(len(STRATEGIES)),
            labels=STRATEGIES,
        )

        ax.set_xlabel(
            "Parent order quantity (shares)"
        )

        ax.set_xticks(
            np.arange(
                -0.5,
                len(QUANTITIES),
                1,
            ),
            minor=True,
        )

        ax.set_yticks(
            np.arange(
                -0.5,
                len(STRATEGIES),
                1,
            ),
            minor=True,
        )

        ax.grid(
            which="minor",
            color="white",
            linestyle="-",
            linewidth=2,
        )

        ax.tick_params(
            which="minor",
            bottom=False,
            left=False,
        )

        ax.tick_params(
            axis="both",
            which="major",
            length=0,
            pad=8,
        )

        for spine in ax.spines.values():
            spine.set_visible(False)

        for row in range(len(STRATEGIES)):
            for column in range(len(QUANTITIES)):
                value = values[row, column]

                if not np.isfinite(value):
                    label = "N/A"
                    text_color = REFERENCE_COLOR

                else:
                    if is_probability:
                        label = f"{value:.0%}"
                    else:
                        label = f"{value:.2f}"

                    red, green, blue, _ = cmap(
                        image.norm(value)
                    )

                    luminance = (
                        0.2126 * red
                        + 0.7152 * green
                        + 0.0722 * blue
                    )

                    text_color = (
                        "white"
                        if luminance < 0.52
                        else TEXT_COLOR
                    )

                ax.text(
                    column,
                    row,
                    label,
                    ha="center",
                    va="center",
                    fontsize=12,
                    fontweight="bold",
                    color=text_color,
                )

        colorbar = figure.colorbar(
            image,
            ax=ax,
            shrink=0.88,
            pad=0.02,
        )

        colorbar.set_label(colorbar_label)

        if is_probability:
            colorbar.ax.yaxis.set_major_formatter(
                PercentFormatter(1.0)
            )

    axes[0].text(
        0,
        -0.32,
        "N/A indicates zero completed orders. "
        "Execution costs are conditional on full completion.",
        transform=axes[0].transAxes,
        fontsize=9,
        color=REFERENCE_COLOR,
        ha="left",
    )

    save_figure(
        figure,
        "strategy_order_size_cost_completion",
    )

    plt.close(figure)


def save_individual(data):
    plots = (
        (
            "strategy_order_size_cost",
            plot_cost_scaling,
        ),
        (
            "strategy_order_size_completion",
            plot_completion,
        ),
        (
            "strategy_order_size_fill_rate",
            plot_fill_rate,
        ),
        (
            "strategy_order_size_crossover",
            plot_crossover,
        ),
        (
            "strategy_order_size_child_orders",
            plot_child_orders,
        ),
        (
            "strategy_order_size_participation",
            plot_participation,
        ),
        (
            "strategy_order_size_unfilled",
            plot_unfilled,
        ),
    )

    for filename, plot in plots:
        figure, ax = plt.subplots(
            figsize=(11, 6.2),
            constrained_layout=True,
        )

        plot(ax, data)

        save_figure(
            figure,
            filename,
        )

        plt.close(figure)

    plot_paired_savings(data)
    plot_cost_completion(data)


def save_overview(data):
    figure, axes = plt.subplots(
        2,
        2,
        figsize=(17, 11),
        constrained_layout=True,
    )

    figure.suptitle(
        "RiskBook | Order Size Sensitivity Analysis",
        fontsize=23,
        fontweight="bold",
        color=TEXT_COLOR,
    )

    plot_cost_scaling(
        axes[0, 0],
        data,
        compact=True,
    )

    plot_completion(
        axes[0, 1],
        data,
        compact=True,
    )

    plot_crossover(
        axes[1, 0],
        data,
        compact=True,
    )

    plot_fill_rate(
        axes[1, 1],
        data,
        compact=True,
    )

    for ax in axes.flat:
        ax.title.set_fontsize(15)

    save_figure(
        figure,
        "strategy_order_size_overview",
    )

    plt.close(figure)


def main():
    configure_style()

    data = load_data()

    print("RiskBook | Order Size Visualization")
    print()

    save_individual(data)
    save_overview(data)

    print()
    print("Parent quantities: 9")
    print("Execution strategies: 3")
    print("Individual figures: 9")
    print("Overview figures: 1")
    print("Output formats: PNG and SVG")
    print("Expected figure files: 20")
    print()
    print("Order-size visualization completed.")


if __name__ == "__main__":
    main()