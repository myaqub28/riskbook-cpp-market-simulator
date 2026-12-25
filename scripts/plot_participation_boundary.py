"""Visualize fine-grained POV participation boundary experiments."""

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

from plot_strategy_participation import (
    DATA_DIRECTORY,
    POV_COLOR,
    TWAP_COLOR,
    TEXT_COLOR,
    GRID_COLOR,
    REFERENCE_COLOR,
    WARNING_COLOR,
    read_csv,
    numeric_array,
)

from validate_participation_boundary import (
    BOUNDARY_RATES,
    REFERENCE_RATE,
    validate_boundary_dataset,
)


ANALYSIS_DIRECTORY = (
    DATA_DIRECTORY / "boundary_analysis"
)


def load_data():
    groups = validate_boundary_dataset(
        DATA_DIRECTORY / "strategy_participation_boundary.csv",
        DATA_DIRECTORY / "strategy_participation.csv",
        DATA_DIRECTORY / "strategy_baseline.csv",
    )

    summary = read_csv(
        ANALYSIS_DIRECTORY / "boundary_summary.csv"
    )

    comparisons = read_csv(
        ANALYSIS_DIRECTORY / "boundary_pairwise.csv"
    )

    thresholds = read_csv(
        ANALYSIS_DIRECTORY / "boundary_thresholds.csv"
    )

    summary.sort(
        key=lambda row: int(row["participation_bps"])
    )

    comparisons = [
        row
        for row in comparisons
        if row["baseline"] == "TWAP"
        and row["alternative"] == "POV"
    ]

    comparisons.sort(
        key=lambda row: int(row["participation_bps"])
    )

    for rows in (summary, comparisons):
        rates = tuple(
            int(row["participation_bps"])
            for row in rows
        )

        if rates != BOUNDARY_RATES:
            raise ValueError(
                "Unexpected boundary participation rates"
            )

    if len(thresholds) != 5:
        raise ValueError(
            "Unexpected completion threshold count"
        )

    reference = groups[REFERENCE_RATE]

    volumes = np.array([
        int(reference[seed]["POV"]["external_traded_volume"])
        for seed in sorted(reference)
    ])

    return {
        "summary": summary,
        "comparisons": comparisons,
        "thresholds": thresholds,
        "volumes": volumes,
        "rates": numeric_array(
            summary,
            "target_participation",
        ),
    }

def format_dollars(value, position=None):
    magnitude = abs(value)

    if np.isclose(magnitude, round(magnitude)):
        formatted = f"{magnitude:,.0f}"
    else:
        formatted = f"{magnitude:,.2f}"

    if value < 0:
        return f"−${formatted}"

    return f"${formatted}"

def configure_axis(ax):
    ax.set_axisbelow(True)

    ax.grid(
        axis="y",
        color=GRID_COLOR,
        linestyle="--",
        linewidth=0.8,
        alpha=0.65,
    )


def configure_participation_axis(
    ax,
    rates,
    compact=False,
):
    configure_axis(ax)

    ticks = rates[::2] if compact else rates

    ax.set_xticks(ticks)

    ax.xaxis.set_major_formatter(
        PercentFormatter(1.0, decimals=1)
    )

    ax.set_xlim(
        rates[0] - 0.0005,
        rates[-1] + 0.0005,
    )

    ax.tick_params(
        axis="x",
        labelrotation=35,
    )

    ax.set_xlabel("Target POV participation")


def probability_errors(values, lower, upper):
    return np.vstack((
        np.maximum(values - lower, 0.0),
        np.maximum(upper - values, 0.0),
    ))


def plot_completion(ax, data, compact=False):
    rows = data["summary"]
    rates = data["rates"]

    values = numeric_array(
        rows,
        "completion_rate",
    )

    lower = numeric_array(
        rows,
        "completion_wilson_lower",
    )

    upper = numeric_array(
        rows,
        "completion_wilson_upper",
    )

    ax.errorbar(
        rates,
        values,
        yerr=probability_errors(
            values,
            lower,
            upper,
        ),
        color=TWAP_COLOR,
        marker="o",
        markersize=6,
        markeredgecolor="white",
        markeredgewidth=0.8,
        linewidth=2.4,
        elinewidth=1.2,
        capsize=4,
        label="95% Wilson interval",
    )

    selected = {600, 630, 640, 650, 660, 680, 750}

    for row, rate, value, high in zip(
        rows,
        rates,
        values,
        upper,
    ):
        if int(row["participation_bps"]) not in selected:
            continue

        ax.annotate(
            f"{value:.0%}",
            (rate, high),
            xytext=(0, 7),
            textcoords="offset points",
            ha="center",
            fontsize=9,
            fontweight="bold",
            color=TEXT_COLOR,
        )

    ax.set_title(
        "POV order completion probability",
        pad=14,
    )

    ax.set_ylabel("Fully completed parent orders")

    ax.yaxis.set_major_formatter(
        PercentFormatter(1.0)
    )

    ax.set_ylim(-0.04, 1.16)

    configure_participation_axis(
        ax,
        rates,
        compact,
    )

    ax.legend(
        loc="lower right",
        fontsize=9,
    )


def plot_volume_prediction(ax, data, compact=False):
    rows = data["summary"]
    rates = data["rates"]

    predicted = numeric_array(
        rows,
        "volume_predicted_completion_rate",
    )

    observed = numeric_array(
        rows,
        "completion_rate",
    )

    mismatches = int(
        numeric_array(
            rows,
            "volume_prediction_mismatches",
        ).sum()
    )

    observations = int(
        numeric_array(
            rows,
            "observations",
        ).sum()
    )

    ax.plot(
        rates,
        predicted,
        color=POV_COLOR,
        linestyle="--",
        linewidth=2.6,
        label="Volume threshold prediction",
        zorder=2,
    )

    ax.scatter(
        rates,
        observed,
        s=48,
        color=TWAP_COLOR,
        edgecolor="white",
        linewidth=0.9,
        label="Observed completion",
        zorder=3,
    )

    ax.text(
        0.97,
        0.08,
        (
            f"{observations:,} POV observations\n"
            f"{mismatches:,} classification mismatches"
        ),
        transform=ax.transAxes,
        ha="right",
        va="bottom",
        fontsize=10,
        color=TEXT_COLOR,
        bbox={
            "boxstyle": "round,pad=0.45",
            "facecolor": "white",
            "edgecolor": GRID_COLOR,
        },
    )

    ax.set_title(
        "Volume-predicted and observed completion",
        pad=14,
    )

    ax.set_ylabel("Completion probability")

    ax.yaxis.set_major_formatter(
        PercentFormatter(1.0)
    )

    ax.set_ylim(-0.04, 1.14)

    configure_participation_axis(
        ax,
        rates,
        compact,
    )

    ax.legend(
        loc="upper left",
        fontsize=9,
    )


def plot_external_volume(ax, data):
    volumes = data["volumes"]
    rows = data["summary"]

    ax.hist(
        volumes,
        bins=14,
        color=POV_COLOR,
        edgecolor="white",
        linewidth=1.1,
        alpha=0.85,
        label="External volume at 6.5% target",
    )

    targets = (
        (600, WARNING_COLOR),
        (640, REFERENCE_COLOR),
        (680, TWAP_COLOR),
    )

    for target, color in targets:
        row = next(
            row
            for row in rows
            if int(row["participation_bps"]) == target
        )

        required = int(
            row["required_external_volume"]
        )

        ax.axvline(
            required,
            color=color,
            linestyle="--",
            linewidth=2,
            label=(
                f"{target / 100:.1f}% requires "
                f"{required:,} shares"
            ),
        )

    ax.set_title(
        "External trading volume and completion requirements",
        pad=15,
    )

    ax.set_xlabel(
        "External traded volume during execution (shares)"
    )

    ax.set_ylabel("Number of experiments")

    ax.xaxis.set_major_formatter(
        FuncFormatter(
            lambda value, position: f"{value:,.0f}"
        )
    )

    ax.yaxis.set_major_locator(
        MaxNLocator(integer=True)
    )

    configure_axis(ax)

    ax.margins(x=0.06)

    bottom, top = ax.get_ylim()

    ax.set_ylim(
        0,
        top * 1.35,
    )

    ax.legend(
        loc="upper center",
        fontsize=9,
        ncol=2,
        frameon=True,
        facecolor="white",
        edgecolor=GRID_COLOR,
        framealpha=1.0,
    )

def draw_savings(
    ax,
    data,
    minimum_rate=610,
    compact=False,
):
    rows = data["comparisons"]

    rates = numeric_array(
        rows,
        "target_participation",
    )

    values = numeric_array(
        rows,
        "mean_savings_dollars",
    )

    lower = numeric_array(
        rows,
        "student_95_lower",
    )

    upper = numeric_array(
        rows,
        "student_95_upper",
    )

    rate_bps = numeric_array(
        rows,
        "participation_bps",
    )

    mask = (
        (rate_bps >= minimum_rate)
        & np.isfinite(values)
        & np.isfinite(lower)
        & np.isfinite(upper)
    )

    x = rates[mask]
    y = values[mask]

    ax.axhline(
        0,
        color=REFERENCE_COLOR,
        linestyle="--",
        linewidth=1.5,
        label="Equal execution cost",
    )

    ax.errorbar(
        x,
        y,
        yerr=probability_errors(
            y,
            lower[mask],
            upper[mask],
        ),
        color=POV_COLOR,
        marker="o",
        markersize=5.5,
        markeredgecolor="white",
        markeredgewidth=0.8,
        linewidth=2.0,
        elinewidth=1.2,
        capsize=4,
        label="95% Student's t interval",
    )

    ax.yaxis.set_major_formatter(
        FuncFormatter(format_dollars)
    )

    ax.set_ylabel("TWAP cost minus POV cost (USD)")

    configure_participation_axis(
        ax,
        x,
        compact,
    )

    ax.legend(
        loc="lower right" if minimum_rate == 610
        else "lower left",
        fontsize=9,
        frameon=True,
        facecolor="white",
        edgecolor=GRID_COLOR,
        framealpha=0.95,
    )

def plot_savings_detail(ax, data):
    draw_savings(
        ax,
        data,
        minimum_rate=620,
        compact=True,
    )

    ax.set_title(
        "Conditional POV savings vs TWAP (6.2%–7.5%)",
        pad=14,
    )

    ax.set_ylim(-16, 6)


def plot_execution_savings(data):
    figure, axes = plt.subplots(
        2,
        1,
        figsize=(12, 10),
        constrained_layout=True,
        height_ratios=[1, 1.4],
    )

    figure.suptitle(
        "Mean POV execution savings relative to TWAP",
        fontsize=19,
        fontweight="bold",
        color=TEXT_COLOR,
    )

    draw_savings(
        axes[0],
        data,
        minimum_rate=610,
    )

    axes[0].set_title(
        "All comparable targets",
        fontsize=14,
        pad=12,
    )

    axes[0].text(
        0.98,
        0.90,
        (
            "6.0% has no comparable pairs\n"
            "6.1% has two comparable pairs"
        ),
        transform=axes[0].transAxes,
        ha="right",
        va="top",
        fontsize=10,
        color=REFERENCE_COLOR,
    )

    draw_savings(
        axes[1],
        data,
        minimum_rate=620,
    )

    axes[1].set_title(
        "Detailed view from 6.2% participation",
        fontsize=14,
        pad=12,
    )

    axes[1].set_ylim(-16, 6)

    save_figure(
        figure,
        "boundary_execution_savings",
    )

    plt.close(figure)


def plot_win_rate(ax, data, compact=False):
    rows = data["comparisons"]
    rates = data["rates"]

    values = numeric_array(
        rows,
        "alternative_win_rate",
    )

    lower = numeric_array(
        rows,
        "win_wilson_lower",
    )

    upper = numeric_array(
        rows,
        "win_wilson_upper",
    )

    mask = np.isfinite(values)

    ax.errorbar(
        rates[mask],
        values[mask],
        yerr=probability_errors(
            values[mask],
            lower[mask],
            upper[mask],
        ),
        color=TWAP_COLOR,
        marker="o",
        markersize=6,
        markeredgecolor="white",
        markeredgewidth=0.8,
        linewidth=2.2,
        elinewidth=1.2,
        capsize=4,
        label="95% Wilson interval",
    )

    ax.axhline(
        0.5,
        color=REFERENCE_COLOR,
        linestyle="--",
        linewidth=1.4,
        label="50% win rate",
    )

    ax.text(
        rates[0],
        0.15,
        "N/A",
        color=REFERENCE_COLOR,
        fontsize=9,
        ha="center",
        fontweight="bold",
    )

    selected = {630, 650, 680, 700, 750}

    for row, x, y, high in zip(
        rows,
        rates,
        values,
        upper,
    ):
        if int(row["participation_bps"]) not in selected:
            continue

        ax.annotate(
            f"{y:.1%}",
            (x, high),
            xytext=(0, 14 if int(row["participation_bps"]) == 680 else 7),
            textcoords="offset points",
            ha="center",
            fontsize=9,
            fontweight="bold",
            color=TEXT_COLOR,
        )

    ax.set_title(
        "POV win rate against TWAP",
        pad=14,
    )

    ax.set_ylabel(
        "Win rate among comparable pairs"
    )

    ax.yaxis.set_major_formatter(
        PercentFormatter(1.0)
    )

    ax.set_ylim(-0.04, 1.06)

    configure_participation_axis(
        ax,
        rates,
        compact,
    )

    ax.legend(
        loc="upper right",
        fontsize=9,
    )


def plot_cost_completion(ax, data):
    rows = data["summary"]

    completion = numeric_array(
        rows,
        "completion_rate",
    )

    costs = numeric_array(
        rows,
        "completed_cost_dollars_mean",
    )

    rates = data["rates"]

    mask = np.isfinite(costs)

    points = ax.scatter(
        completion[mask],
        costs[mask],
        c=rates[mask] * 100,
        cmap="viridis",
        s=58,
        edgecolor="white",
        linewidth=1.1,
        zorder=3,
    )

    selected = {610, 630, 640, 650, 660, 680, 750}

    for row, x, y, rate in zip(
        rows,
        completion,
        costs,
        rates,
    ):
        if int(row["participation_bps"]) not in selected:
            continue

        if not np.isfinite(y):
            continue

        if int(row["participation_bps"]) == 680:
            offset = (-12, -12)
            alignment = "right"
        elif x >= 0.90:
            offset = (-12, 0)
            alignment = "right"
        else:
            offset = (10, 5)
            alignment = "left"

        ax.annotate(
            f"{rate:.1%}",
            (x, y),
            xytext=offset,
            textcoords="offset points",
            ha=alignment,
            va="center",
            fontsize=10,
            fontweight="bold",
            color=TEXT_COLOR,
        )

    colorbar = ax.figure.colorbar(
        points,
        ax=ax,
        pad=0.025,
    )

    colorbar.set_label(
        "Target POV participation"
    )

    colorbar.ax.yaxis.set_major_formatter(
        PercentFormatter(100, decimals=1)
    )

    ax.set_title(
        "POV execution cost and completion trade-off",
        pad=15,
    )

    ax.set_xlabel(
        "Observed completion probability"
    )

    ax.set_ylabel(
        "Mean cost among completed orders (USD)"
    )

    ax.xaxis.set_major_formatter(
        PercentFormatter(1.0)
    )

    ax.yaxis.set_major_formatter(
        FuncFormatter(format_dollars)
    )

    ax.set_xlim(-0.04, 1.08)

    ax.margins(y=0.17)

    configure_axis(ax)


def plot_thresholds(ax, data):
    rows = data["thresholds"]

    required = numeric_array(
        rows,
        "required_completion_rate",
    )

    targets = numeric_array(
        rows,
        "minimum_tested_participation_rate",
    )

    observed = numeric_array(
        rows,
        "observed_completion_rate",
    )

    positions = np.arange(len(rows))

    ax.barh(
        positions,
        targets,
        color=POV_COLOR,
        height=0.60,
        alpha=0.90,
    )

    for position, target, actual in zip(
        positions,
        targets,
        observed,
    ):
        if not np.isfinite(target):
            continue

        ax.text(
            target + 0.001,
            position,
            f"{target:.1%} target  |  {actual:.0%} observed",
            va="center",
            ha="left",
            fontsize=10,
            fontweight="bold",
            color=TEXT_COLOR,
        )

    ax.set_yticks(
        positions,
        [f"{value:.0%}" for value in required],
    )

    ax.invert_yaxis()

    ax.xaxis.set_major_formatter(
        PercentFormatter(1.0, decimals=1)
    )

    ax.set_xlim(0, 0.099)

    ax.set_axisbelow(True)

    ax.grid(
        axis="x",
        color=GRID_COLOR,
        linestyle="--",
        linewidth=0.8,
        alpha=0.65,
    )

    ax.set_title(
        "Minimum tested POV participation by completion requirement",
        pad=15,
    )

    ax.set_xlabel(
        "Minimum tested participation target"
    )

    ax.set_ylabel(
        "Required observed completion rate"
    )


def save_individual(data):
    plots = (
        (
            "boundary_completion",
            plot_completion,
        ),
        (
            "boundary_volume_prediction",
            plot_volume_prediction,
        ),
        (
            "boundary_external_volume",
            plot_external_volume,
        ),
        (
            "boundary_win_rate",
            plot_win_rate,
        ),
        (
            "boundary_cost_completion",
            plot_cost_completion,
        ),
        (
            "boundary_thresholds",
            plot_thresholds,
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

    plot_execution_savings(data)


def save_overview(data):
    figure, axes = plt.subplots(
        2,
        2,
        figsize=(17, 11),
        constrained_layout=True,
    )

    figure.suptitle(
        "RiskBook | POV Participation Boundary Analysis",
        fontsize=23,
        fontweight="bold",
        color=TEXT_COLOR,
    )

    plot_completion(
        axes[0, 0],
        data,
        compact=True,
    )

    plot_volume_prediction(
        axes[0, 1],
        data,
        compact=True,
    )

    plot_savings_detail(
        axes[1, 0],
        data,
    )

    plot_win_rate(
        axes[1, 1],
        data,
        compact=True,
    )

    for ax in axes.flat:
        ax.title.set_fontsize(15)

    save_figure(
        figure,
        "boundary_analysis_overview",
    )

    plt.close(figure)


def main():
    configure_style()

    data = load_data()

    print("RiskBook | Participation Boundary Visualization")
    print()

    save_individual(data)
    save_overview(data)

    print()
    print("Participation configurations: 16")
    print("Individual figures: 7")
    print("Overview figures: 1")
    print("Output formats: PNG and SVG")
    print("Expected figure files: 16")
    print()
    print("Boundary visualization completed.")


if __name__ == "__main__":
    main()