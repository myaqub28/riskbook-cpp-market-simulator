from pathlib import Path

import matplotlib

matplotlib.use("Agg")

import matplotlib.pyplot as plt
import numpy as np

from matplotlib.ticker import StrMethodFormatter

from analyze_execution_results import calculate_statistics

from validate_execution_results import (
    EXPECTED_EXPERIMENTS,
    load_results,
    require,
    validate_pair,
)

PROJECT_ROOT = Path(__file__).resolve().parent.parent

FIGURE_DIRECTORY = PROJECT_ROOT / "docs" / "figures"

IMMEDIATE_COLOR = "#475569"
TWAP_COLOR = "#0F766E"
SAVINGS_COLOR = "#1D4ED8"

TEXT_COLOR = "#0F172A"
GRID_COLOR = "#CBD5E1"
REFERENCE_COLOR = "#64748B"

PNG_DPI = 200

def configure_style() -> None:
    plt.rcParams.update({
        "figure.facecolor": "white",
        "axes.facecolor": "white",
        "axes.edgecolor": GRID_COLOR,
        "axes.labelcolor": TEXT_COLOR,
        "axes.titlecolor": TEXT_COLOR,
        "axes.titleweight": "bold",
        "axes.titlesize": 17,
        "axes.labelsize": 12,
        "axes.spines.top": False,
        "axes.spines.right": False,
        "xtick.color": IMMEDIATE_COLOR,
        "ytick.color": IMMEDIATE_COLOR,
        "xtick.labelsize": 11,
        "ytick.labelsize": 11,
        "legend.frameon": False,
        "legend.fontsize": 11,
        "font.family": "DejaVu Sans",
        "svg.fonttype": "none",
        "svg.hashsalt": "riskbook-execution",
    })

def load_experiment_data() -> dict[str, np.ndarray]:
    results = load_results()

    require(
        len(results) == EXPECTED_EXPERIMENTS,
        "Unexpected experiment count",
    )

    seeds = [int(row["seed"]) for row in results]

    require(
        seeds == list(range(1, EXPECTED_EXPERIMENTS + 1)),
        "Unexpected seed sequence",
    )

    for row in results:
        validate_pair(row)

    comparable = [
        row
        for row in results
        if row["savings_dollars"] != ""
        and row["savings_bps"] != ""
    ]

    require(
        len(comparable) == EXPECTED_EXPERIMENTS,
        "Expected 100 comparable baseline observations",
    )

    return {
        "seed": np.array(
            [int(row["seed"]) for row in comparable]
        ),
        "immediate": np.array(
            [
                float(row["immediate_cost_dollars"])
                for row in comparable
            ]
        ),
        "twap": np.array(
            [
                float(row["twap_cost_dollars"])
                for row in comparable
            ]
        ),
        "savings": np.array(
            [
                float(row["savings_dollars"])
                for row in comparable
            ]
        ),
        "savings_bps": np.array(
            [
                float(row["savings_bps"])
                for row in comparable
            ]
        ),
    }

def save_figure(
    figure: plt.Figure,
    filename: str,
) -> None:
    FIGURE_DIRECTORY.mkdir(
        parents=True,
        exist_ok=True,
    )

    png_path = FIGURE_DIRECTORY / f"{filename}.png"

    svg_path = FIGURE_DIRECTORY / f"{filename}.svg"

    figure.savefig(
        png_path,
        dpi=PNG_DPI,
        bbox_inches="tight",
        facecolor="white",
    )

    figure.savefig(
        svg_path,
        bbox_inches="tight",
        facecolor="white",
        metadata={"Date": None},
    )

    plt.close(figure)

    print(f"Saved {png_path.name}")
    print(f"Saved {svg_path.name}")

def plot_cost_distributions(
    data: dict[str, np.ndarray],
) -> None:
    immediate = data["immediate"]
    twap = data["twap"]

    figure, axis = plt.subplots(
        figsize=(10, 6),
        layout="constrained",
    )

    combined = np.concatenate(
        [immediate, twap]
    )

    bins = np.histogram_bin_edges(
        combined,
        bins=16,
    )

    axis.hist(
        immediate,
        bins=bins,
        color=IMMEDIATE_COLOR,
        alpha=0.55,
        edgecolor="white",
        linewidth=0.9,
        label="Immediate",
    )

    axis.hist(
        twap,
        bins=bins,
        color=TWAP_COLOR,
        alpha=0.55,
        edgecolor="white",
        linewidth=0.9,
        label="TWAP",
    )

    immediate_mean = np.mean(immediate)
    twap_mean = np.mean(twap)

    axis.axvline(
        immediate_mean,
        color=IMMEDIATE_COLOR,
        linestyle="--",
        linewidth=2,
        label=f"Immediate mean = ${immediate_mean:,.2f}",
    )

    axis.axvline(
        twap_mean,
        color=TWAP_COLOR,
        linestyle="--",
        linewidth=2,
        label=f"TWAP mean = ${twap_mean:,.2f}",
    )

    axis.set_title(
        "Execution cost distributions",
        pad=16,
    )

    axis.set_xlabel("Execution cost (USD)")
    axis.set_ylabel("Number of experiments")

    axis.xaxis.set_major_formatter(
        StrMethodFormatter("${x:,.0f}")
    )

    axis.set_axisbelow(True)

    axis.grid(
        axis="y",
        linestyle="--",
        color=GRID_COLOR,
        alpha=0.6,
    )

    axis.legend()

    save_figure(
        figure,
        "execution_cost_distribution",
    )

def plot_paired_execution(
    data: dict[str, np.ndarray],
) -> None:
    immediate = data["immediate"]
    twap = data["twap"]

    figure, axis = plt.subplots(
        figsize=(8, 8),
        layout="constrained",
    )

    lower = min(
        immediate.min(),
        twap.min(),
    )

    upper = max(
        immediate.max(),
        twap.max(),
    )

    padding = (upper - lower) * 0.08

    lower -= padding
    upper += padding

    axis.plot(
        [lower, upper],
        [lower, upper],
        color=REFERENCE_COLOR,
        linestyle="--",
        linewidth=1.8,
        label="Equal execution cost",
        zorder=1,
    )

    axis.scatter(
        immediate,
        twap,
        s=52,
        color=TWAP_COLOR,
        alpha=0.8,
        edgecolors="white",
        linewidths=0.6,
        label=f"Paired simulations (n={len(immediate)})",
        zorder=3,
    )

    correlation = np.corrcoef(
        immediate,
        twap,
    )[0, 1]

    twap_wins = np.count_nonzero(
        data["savings"] > 1e-9
    )

    win_rate = twap_wins / len(immediate) * 100.0

    annotation = (
        f"Pearson r = {correlation:.3f}\n"
        f"TWAP win rate = {win_rate:.1f}%"
    )

    axis.text(
        0.97,
        0.04,
        annotation,
        transform=axis.transAxes,
        ha="right",
        va="bottom",
        fontsize=11,
        color=TEXT_COLOR,
        bbox={
            "boxstyle": "round,pad=0.5",
            "facecolor": "white",
            "edgecolor": GRID_COLOR,
            "alpha": 0.95,
        },
    )

    axis.set_xlim(lower, upper)
    axis.set_ylim(lower, upper)

    axis.set_aspect("equal", adjustable="box")

    axis.set_title(
        "Paired execution costs",
        pad=16,
    )

    axis.set_xlabel("Immediate execution cost (USD)")
    axis.set_ylabel("TWAP execution cost (USD)")

    axis.xaxis.set_major_formatter(
        StrMethodFormatter("${x:,.0f}")
    )

    axis.yaxis.set_major_formatter(
        StrMethodFormatter("${x:,.0f}")
    )

    axis.set_axisbelow(True)

    axis.grid(
        linestyle="--",
        color=GRID_COLOR,
        alpha=0.5,
    )

    axis.legend(loc="upper left")

    save_figure(
        figure,
        "paired_execution_costs",
    )

def plot_savings_distribution(
    data: dict[str, np.ndarray],
) -> None:
    savings = data["savings"]

    figure, axis = plt.subplots(
        figsize=(10, 6),
        layout="constrained",
    )

    axis.hist(
        savings,
        bins=14,
        color=SAVINGS_COLOR,
        alpha=0.85,
        edgecolor="white",
        linewidth=1.0,
        label="Paired savings",
    )

    average = np.mean(savings)

    axis.axvline(
        average,
        color=TEXT_COLOR,
        linestyle="--",
        linewidth=2,
        label=f"Mean = ${average:,.2f}",
    )

    axis.axvline(
        0.0,
        color=REFERENCE_COLOR,
        linestyle=":",
        linewidth=1.8,
        label="Equal execution cost",
    )

    axis.set_title(
        "Distribution of TWAP execution savings",
        pad=16,
    )

    axis.set_xlabel(
        "Immediate cost minus TWAP cost (USD)"
    )

    axis.set_ylabel("Number of experiments")

    axis.xaxis.set_major_formatter(
        StrMethodFormatter("${x:,.0f}")
    )

    axis.set_axisbelow(True)

    axis.grid(
        axis="y",
        linestyle="--",
        color=GRID_COLOR,
        alpha=0.6,
    )

    axis.legend()

    save_figure(
        figure,
        "execution_savings_distribution",
    )

def draw_cost_boxplot(
    axis,
    data: dict[str, np.ndarray],
) -> None:
    values = [
        data["immediate"],
        data["twap"],
    ]

    colors = [
        IMMEDIATE_COLOR,
        TWAP_COLOR,
    ]
    boxes = axis.boxplot(
        values,
        tick_labels=["Immediate", "TWAP"],
        patch_artist=True,
        widths=0.52,
        showmeans=True,
        medianprops={
            "color": "white",
            "linewidth": 2.5,
        },
        meanprops={
            "marker": "D",
            "markerfacecolor": "white",
            "markeredgecolor": TEXT_COLOR,
            "markersize": 7,
        },
        whiskerprops={
            "color": IMMEDIATE_COLOR,
            "linewidth": 1.5,
        },
        capprops={
            "color": IMMEDIATE_COLOR,
            "linewidth": 1.5,
        },
        flierprops={
            "marker": "o",
            "markerfacecolor": "white",
            "markeredgecolor": IMMEDIATE_COLOR,
            "markersize": 5,
        },
    )
    for box, color in zip(boxes["boxes"], colors):
        box.set_facecolor(color)
        box.set_edgecolor(color)
        box.set_alpha(0.88)
    axis.set_title(
        "Execution cost comparison",
        pad=14,
    )

    axis.set_ylabel("Execution cost (USD)")

    axis.yaxis.set_major_formatter(
        StrMethodFormatter("${x:,.0f}")
    )

    axis.set_axisbelow(True)

    axis.grid(
        axis="y",
        linestyle="--",
        color=GRID_COLOR,
        alpha=0.6,
    )

    axis.text(
        0.02,
        0.02,
        "White line = median    Diamond = mean",
        transform=axis.transAxes,
        fontsize=9,
        color=REFERENCE_COLOR,
        va="bottom",
    )

    axis.margins(y=0.15)
def draw_confidence_intervals(
    axis,
    statistics: dict[str, float],
) -> None:
    average = statistics["mean"]

    intervals = [
        (
            "Student's t",
            statistics["ci_95_lower"],
            statistics["ci_95_upper"],
            SAVINGS_COLOR,
        ),
        (
            "Bootstrap",
            statistics["bootstrap_95_lower"],
            statistics["bootstrap_95_upper"],
            TWAP_COLOR,
        ),
    ]
    for position, (_, lower, upper, color) in enumerate(intervals):
        axis.errorbar(
            average,
            position,
            xerr=[
                [average - lower],
                [upper - average],
            ],
            fmt="o",
            color=color,
            markersize=9,
            linewidth=3,
            capsize=8,
            capthick=2,
        )
        axis.annotate(
            f"${lower:.2f}",
            (lower, position),
            xytext=(0, 15),
            textcoords="offset points",
            ha="center",
            fontsize=10,
            color=TEXT_COLOR,
        )

        axis.annotate(
            f"${upper:.2f}",
            (upper, position),
            xytext=(0, 15),
            textcoords="offset points",
            ha="center",
            fontsize=10,
            color=TEXT_COLOR,
        )
    axis.axvline(
        average,
        color=REFERENCE_COLOR,
        linestyle="--",
        linewidth=1.5,
        alpha=0.8,
    )

    axis.set_yticks(
        [0, 1],
        labels=["Student's t", "Bootstrap"],
    )

    axis.set_ylim(-0.55, 1.55)

    axis.margins(x=0.18)

    axis.set_title(
        "95% confidence intervals for mean savings",
        pad=14,
    )

    axis.set_xlabel("Mean execution savings (USD)")

    axis.xaxis.set_major_formatter(
        StrMethodFormatter("${x:,.2f}")
    )

    axis.set_axisbelow(True)

    axis.grid(
        axis="x",
        linestyle="--",
        color=GRID_COLOR,
        alpha=0.6,
    )

    axis.text(
        0.5,
        0.05,
        f"Observed mean = ${average:.2f}",
        transform=axis.transAxes,
        ha="center",
        fontsize=10,
        color=REFERENCE_COLOR,
    )
def draw_cumulative_mean(
    axis,
    data: dict[str, np.ndarray],
) -> None:
    savings = data["savings"]

    counts = np.arange(
        1,
        len(savings) + 1,
    )

    cumulative_mean = np.cumsum(savings) / counts

    final_mean = np.mean(savings)
    axis.plot(
        counts,
        cumulative_mean,
        color=SAVINGS_COLOR,
        linewidth=2.2,
        label="Cumulative mean",
    )

    axis.axhline(
        final_mean,
        color=REFERENCE_COLOR,
        linestyle="--",
        linewidth=1.7,
        label=f"Full-sample mean = ${final_mean:.2f}",
    )

    axis.scatter(
        counts[-1],
        cumulative_mean[-1],
        color=TWAP_COLOR,
        edgecolors="white",
        linewidths=1.0,
        s=85,
        zorder=4,
    )
    axis.set_title(
        "Cumulative mean execution savings",
        pad=14,
    )

    axis.set_xlabel("Number of paired experiments")
    axis.set_ylabel("Mean savings (USD)")

    axis.set_xlim(1, len(savings) + 2)

    axis.yaxis.set_major_formatter(
        StrMethodFormatter("${x:,.2f}")
    )

    axis.set_axisbelow(True)

    axis.grid(
        linestyle="--",
        color=GRID_COLOR,
        alpha=0.5,
    )

    axis.legend()
def draw_paired_scatter(
    axis,
    data: dict[str, np.ndarray],
) -> None:
    immediate = data["immediate"]
    twap = data["twap"]

    lower = min(immediate.min(), twap.min())
    upper = max(immediate.max(), twap.max())

    padding = (upper - lower) * 0.08

    lower -= padding
    upper += padding

    axis.plot(
        [lower, upper],
        [lower, upper],
        color=REFERENCE_COLOR,
        linestyle="--",
        linewidth=1.5,
        label="Equal execution cost",
    )

    axis.scatter(
        immediate,
        twap,
        color=TWAP_COLOR,
        alpha=0.8,
        edgecolors="white",
        linewidths=0.5,
        s=30,
    )

    axis.set_xlim(lower, upper)
    axis.set_ylim(lower, upper)

    axis.set_aspect("equal", adjustable="box")

    axis.set_title(
        "Paired execution costs",
        pad=14,
    )

    axis.set_xlabel("Immediate cost (USD)")
    axis.set_ylabel("TWAP cost (USD)")

    axis.xaxis.set_major_formatter(
        StrMethodFormatter("${x:,.0f}")
    )

    axis.yaxis.set_major_formatter(
        StrMethodFormatter("${x:,.0f}")
    )

    axis.set_axisbelow(True)

    axis.grid(
        linestyle="--",
        color=GRID_COLOR,
        alpha=0.5,
    )

    axis.legend(loc="upper left", fontsize=9)
def plot_additional_figures(
    data: dict[str, np.ndarray],
    statistics: dict[str, float],
) -> None:
    figure, axis = plt.subplots(
        figsize=(9, 6),
        layout="constrained",
    )

    draw_cost_boxplot(axis, data)

    save_figure(
        figure,
        "execution_cost_boxplot",
    )

    figure, axis = plt.subplots(
        figsize=(10, 5),
        layout="constrained",
    )

    draw_confidence_intervals(axis, statistics)

    save_figure(
        figure,
        "execution_confidence_intervals",
    )

    figure, axis = plt.subplots(
        figsize=(10, 6),
        layout="constrained",
    )

    draw_cumulative_mean(axis, data)

    save_figure(
        figure,
        "execution_mean_convergence",
    )
def plot_execution_dashboard(
    data: dict[str, np.ndarray],
    statistics: dict[str, float],
) -> None:
    figure, axes = plt.subplots(
        2,
        2,
        figsize=(16, 11),
        layout="constrained",
    )

    figure.suptitle(
        "RiskBook | Execution Strategy Analysis",
        fontsize=23,
        fontweight="bold",
        color=TEXT_COLOR,
    )
    draw_cost_boxplot(
        axes[0, 0],
        data,
    )

    draw_paired_scatter(
        axes[0, 1],
        data,
    )

    draw_confidence_intervals(
        axes[1, 0],
        statistics,
    )

    draw_cumulative_mean(
        axes[1, 1],
        data,
    )
    for axis in axes.flat:
        axis.title.set_fontsize(14)
        axis.xaxis.label.set_fontsize(11)
        axis.yaxis.label.set_fontsize(11)
        axis.tick_params(labelsize=10)

    save_figure(
        figure,
        "execution_research_overview",
    )

def main() -> None:
    configure_style()

    data = load_experiment_data()

    print("RiskBook | Execution Research Visualizations")
    print()

    print(f"Paired observations: {len(data['seed'])}")

    correlation = np.corrcoef(
        data["immediate"],
        data["twap"],
    )[0, 1]

    print(f"Pearson correlation: {correlation:.6f}")

    print(
        f"Mean savings: ${np.mean(data['savings']):,.4f}"
    )

    print()

    plot_cost_distributions(data)

    plot_paired_execution(data)

    plot_savings_distribution(data)

    statistics = calculate_statistics(
        data["savings"].tolist()
    )

    plot_additional_figures(
        data,
        statistics,
    )

    plot_execution_dashboard(
        data,
        statistics,
    )

    print()
    print("All execution figures generated successfully.")


if __name__ == "__main__":
    main()
