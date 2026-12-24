import csv
from pathlib import Path

import matplotlib

matplotlib.use("Agg")

import matplotlib.pyplot as plt
from matplotlib.ticker import FuncFormatter

ROOT = Path(__file__).resolve().parent.parent

RESULTS = ROOT / "benchmarks" / "results"

FIGURES = ROOT / "docs" / "figures"

BASELINE_COLOR = "#475569"
OPTIMIZED_COLOR = "#0F766E"
SPEEDUP_COLOR = "#1D4ED8"

LABELS = [
    "10K",
    "50K",
    "100K",
    "250K",
    "500K",
    "1M",
]

def configure_style() -> None:
    plt.rcParams.update({
        "font.family": "DejaVu Sans",
        "font.size": 10,
        "axes.titlesize": 13,
        "axes.titleweight": "bold",
        "axes.labelsize": 11,
        "axes.spines.top": False,
        "axes.spines.right": False,
        "axes.edgecolor": "#CBD5E1",
        "axes.labelcolor": "#334155",
        "axes.titlecolor": "#0F172A",
        "xtick.color": "#475569",
        "ytick.color": "#475569",
        "text.color": "#0F172A",
        "figure.facecolor": "white",
        "axes.facecolor": "white",
        "grid.color": "#E2E8F0",
        "grid.linewidth": 0.8,
        "legend.frameon": False,
        "svg.fonttype": "none",
    })

def load_csv(filename: str) -> list[dict]:
    path = RESULTS / filename

    with path.open(
        "r",
        newline="",
        encoding="utf-8",
    ) as file:
        return list(csv.DictReader(file))

def load_comparison() -> list[dict]:
    rows = load_csv("performance_comparison.csv")

    rows.sort(key=lambda row: int(row["events"]))

    expected = [
        10_000,
        50_000,
        100_000,
        250_000,
        500_000,
        1_000_000,
    ]

    actual = [
        int(row["events"])
        for row in rows
    ]

    if actual != expected:
        raise ValueError("Unexpected benchmark workloads")

    if any(
        row["financial_metrics_match"] != "True"
        for row in rows
    ):
        raise ValueError("Financial metric mismatch")

    return rows

def format_axis(ax) -> None:
    ax.set_xticks(range(len(LABELS)))
    ax.set_xticklabels(LABELS)

    ax.set_xlabel("Simulated market events")

    ax.grid(
        axis="y",
        linestyle="--",
        alpha=0.8,
    )

    ax.set_axisbelow(True)

def plot_runtime(ax, rows: list[dict]) -> None:
    positions = range(len(rows))

    baseline = [
        float(row["baseline_median_seconds"])
        for row in rows
    ]

    optimized = [
        float(row["optimized_median_seconds"])
        for row in rows
    ]

    ax.plot(
        positions,
        baseline,
        color=BASELINE_COLOR,
        marker="o",
        linewidth=2.3,
        markersize=6,
        label="Baseline",
    )

    ax.plot(
        positions,
        optimized,
        color=OPTIMIZED_COLOR,
        marker="s",
        linewidth=2.3,
        markersize=6,
        label="Optimized",
    )

    ax.set_yscale("log")

    ax.set_title("Runtime by workload")

    ax.set_ylabel("Median runtime (seconds, log scale)")

    ax.legend()

    format_axis(ax)

def plot_throughput(ax, rows: list[dict]) -> None:
    positions = range(len(rows))

    baseline = [
        float(row["baseline_median_throughput"])
        for row in rows
    ]

    optimized = [
        float(row["optimized_median_throughput"])
        for row in rows
    ]

    ax.plot(
        positions,
        baseline,
        color=BASELINE_COLOR,
        marker="o",
        linewidth=2.3,
        markersize=6,
        label="Baseline",
    )

    ax.plot(
        positions,
        optimized,
        color=OPTIMIZED_COLOR,
        marker="s",
        linewidth=2.3,
        markersize=6,
        label="Optimized",
    )

    ax.yaxis.set_major_formatter(
        FuncFormatter(
            lambda value, _: f"{value / 1_000_000:.1f}M"
        )
    )

    ax.set_ylim(bottom=0)

    ax.set_title("Processing throughput")

    ax.set_ylabel("Median events per second")

    ax.legend()

    format_axis(ax)

def plot_speedup(ax, rows: list[dict]) -> None:
    positions = range(len(rows))

    speedups = [
        float(row["speedup"])
        for row in rows
    ]

    bars = ax.bar(
        positions,
        speedups,
        width=0.65,
        color=SPEEDUP_COLOR,
    )

    for bar, speedup in zip(bars, speedups):
        ax.annotate(
            f"{speedup:.2f}×",
            xy=(
                bar.get_x() + bar.get_width() / 2,
                bar.get_height(),
            ),
            xytext=(0, 5),
            textcoords="offset points",
            ha="center",
            va="bottom",
            fontsize=9,
            fontweight="bold",
        )

    ax.axhline(
        1.0,
        color="#64748B",
        linestyle="--",
        linewidth=1,
        label="Equal performance",
    )

    ax.set_ylim(0, max(speedups) * 1.18)

    ax.set_title("Cancellation optimization speedup")

    ax.set_ylabel("Baseline runtime / optimized runtime")

    ax.legend()

    format_axis(ax)

def plot_variability(ax, rows: list[dict]) -> None:
    baseline = load_csv("baseline_raw.csv")
    optimized = load_csv("optimized_raw.csv")

    datasets = [
        (baseline, BASELINE_COLOR, -0.13, "Baseline", "o"),
        (optimized, OPTIMIZED_COLOR, 0.13, "Optimized", "s"),
    ]

    for data, color, offset, label, marker in datasets:
        for index, row in enumerate(rows):
            events = int(row["events"])

            values = sorted(
                float(run["runtime_seconds"])
                for run in data
                if int(run["events"]) == events
            )

            if len(values) != 5:
                raise ValueError(
                    f"Expected five runs for {events} events"
                )

            position = index + offset

            ax.vlines(
                position,
                min(values),
                max(values),
                color=color,
                linewidth=1.5,
                alpha=0.7,
            )

            ax.scatter(
                [position] * len(values),
                values,
                color=color,
                marker=marker,
                s=22,
                alpha=0.65,
                label=label if index == 0 else None,
            )

            ax.hlines(
                values[len(values) // 2],
                position - 0.085,
                position + 0.085,
                color=color,
                linewidth=2.5,
            )

    ax.set_yscale("log")

    ax.set_title("Runtime variability across five runs")

    ax.set_ylabel("Individual runtime (seconds, log scale)")

    ax.legend()

    format_axis(ax)

def save_figure(fig, name: str) -> None:
    fig.savefig(
        FIGURES / f"{name}.png",
        dpi=300,
        bbox_inches="tight",
        facecolor="white",
    )

    fig.savefig(
        FIGURES / f"{name}.svg",
        bbox_inches="tight",
        facecolor="white",
        metadata={"Date": None},
    )

    plt.close(fig)

def main() -> None:
    configure_style()

    FIGURES.mkdir(
        parents=True,
        exist_ok=True,
    )

    rows = load_comparison()

    charts = [
        ("runtime_scaling", plot_runtime),
        ("throughput_scaling", plot_throughput),
        ("cancellation_speedup", plot_speedup),
        ("runtime_variability", plot_variability),
    ]

    for filename, plot_function in charts:
        fig, ax = plt.subplots(
            figsize=(8, 5),
            constrained_layout=True,
        )

        plot_function(ax, rows)

        save_figure(fig, filename)

        print(f"Generated {filename}")

    fig, axes = plt.subplots(
        2,
        2,
        figsize=(15, 10),
        constrained_layout=True,
    )

    fig.suptitle(
        "RiskBook | Order Cancellation Performance",
        fontsize=19,
        fontweight="bold",
    )

    for ax, (_, plot_function) in zip(
        axes.flat,
        charts,
    ):
        plot_function(ax, rows)

    save_figure(fig, "performance_overview")

    print("\nAll benchmark figures generated successfully.")


if __name__ == "__main__":
    main()
