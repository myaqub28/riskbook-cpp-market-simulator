import csv

import matplotlib

matplotlib.use("Agg")

import matplotlib.pyplot as plt
import numpy as np

from matplotlib.colors import LinearSegmentedColormap
from matplotlib.ticker import PercentFormatter

from plot_execution_results import (
    TEXT_COLOR,
    configure_style,
    save_figure,
)

from validate_market_activity import (
    ARRIVAL_RATES,
    EXECUTION_DURATIONS,
    SUMMARY_FILE,
    main as validate_market_activity,
)

FILL_COLORMAP = LinearSegmentedColormap.from_list(
    "riskbook_fill",
    [
        "#F0FDFA",
        "#99F6E4",
        "#2DD4BF",
        "#0D9488",
        "#115E59",
    ],
)

SAVINGS_COLORMAP = LinearSegmentedColormap.from_list(
    "riskbook_savings",
    [
        "#EFF6FF",
        "#BFDBFE",
        "#60A5FA",
        "#2563EB",
        "#1E3A8A",
    ],
)

MISSING_COLOR = "#E2E8F0"

FILL_COLORMAP.set_bad(MISSING_COLOR)

SAVINGS_COLORMAP.set_bad(MISSING_COLOR)

def load_summary() -> list[dict[str, str]]:
    validate_market_activity()

    with SUMMARY_FILE.open(
        newline="",
        encoding="utf-8",
    ) as file:
        rows = list(csv.DictReader(file))

    expected_count = (
        len(ARRIVAL_RATES)
        * len(EXECUTION_DURATIONS)
    )

    if len(rows) != expected_count:
        raise ValueError(
            "Unexpected market activity summary size"
        )

    return rows

def build_matrix(
    rows: list[dict[str, str]],
    metric: str,
) -> np.ndarray:
    matrix = np.full(
        (
            len(ARRIVAL_RATES),
            len(EXECUTION_DURATIONS),
        ),
        np.nan,
        dtype=float,
    )

    for row in rows:
        rate = int(row["arrival_rate"])

        duration = int(row["execution_duration"])

        row_index = ARRIVAL_RATES.index(rate)

        column_index = EXECUTION_DURATIONS.index(duration)

        value = row[metric]

        if value != "":
            matrix[row_index, column_index] = float(value)

    return matrix

def draw_heatmap(
    axis,
    matrix: np.ndarray,
    title: str,
    percentage: bool,
) -> None:
    if percentage:
        colormap = FILL_COLORMAP

        minimum = 0.0
        maximum = 1.0

        colorbar_label = "Rate"
    else:
        colormap = SAVINGS_COLORMAP

        minimum = 0.0

        maximum = float(
            np.ceil(np.nanmax(matrix) * 2.0) / 2.0
        )

        colorbar_label = "Savings (bps)"

    image = axis.imshow(
        np.ma.masked_invalid(matrix),
        cmap=colormap,
        vmin=minimum,
        vmax=maximum,
        aspect="auto",
        interpolation="nearest",
    )

    axis.set_xticks(
        np.arange(len(EXECUTION_DURATIONS)),
        labels=[
            str(duration)
            for duration in EXECUTION_DURATIONS
        ],
    )

    axis.set_yticks(
        np.arange(len(ARRIVAL_RATES)),
        labels=[
            str(rate)
            for rate in ARRIVAL_RATES
        ],
    )

    axis.set_xlabel("Execution duration (seconds)")

    axis.set_ylabel("Background events per second")

    axis.set_title(
        title,
        pad=14,
    )

    axis.set_xticks(
        np.arange(matrix.shape[1] + 1) - 0.5,
        minor=True,
    )

    axis.set_yticks(
        np.arange(matrix.shape[0] + 1) - 0.5,
        minor=True,
    )

    axis.grid(
        which="minor",
        color="white",
        linewidth=2,
    )

    axis.tick_params(
        which="minor",
        bottom=False,
        left=False,
    )

    for spine in axis.spines.values():
        spine.set_visible(False)

    for row_index in range(matrix.shape[0]):
        for column_index in range(matrix.shape[1]):
            value = matrix[row_index, column_index]

            if np.isnan(value):
                label = "N/A"

                text_color = "#64748B"

            else:
                if percentage:
                    label = f"{value:.1%}"
                else:
                    label = f"{value:.2f}"

                normalized = (
                    (value - minimum)
                    / (maximum - minimum)
                )

                text_color = (
                    "white"
                    if normalized >= 0.70
                    else TEXT_COLOR
                )

            axis.text(
                column_index,
                row_index,
                label,
                ha="center",
                va="center",
                fontsize=11,
                fontweight="bold",
                color=text_color,
            )

    colorbar = axis.figure.colorbar(
        image,
        ax=axis,
        fraction=0.046,
        pad=0.04,
    )

    colorbar.set_label(
        colorbar_label,
        fontsize=10,
    )

    colorbar.ax.tick_params(labelsize=9)

    if percentage:
        colorbar.ax.yaxis.set_major_formatter(
            PercentFormatter(xmax=1.0)
        )

    colorbar.outline.set_visible(False)

FIGURES = (
    (
        "mean_immediate_fill_rate",
        "Immediate execution mean fill rate",
        "market_activity_immediate_fill",
        True,
    ),
    (
        "mean_twap_fill_rate",
        "TWAP mean fill rate",
        "market_activity_twap_fill",
        True,
    ),
    (
        "twap_completion_rate",
        "TWAP full order completion rate",
        "market_activity_twap_completion",
        True,
    ),
    (
        "mean_savings_bps",
        "Mean TWAP savings for comparable pairs",
        "market_activity_savings",
        False,
    ),
)

def plot_individual_heatmaps(
    rows: list[dict[str, str]],
) -> None:
    for metric, title, filename, percentage in FIGURES:
        matrix = build_matrix(
            rows,
            metric,
        )

        figure, axis = plt.subplots(
            figsize=(10, 6),
            layout="constrained",
        )

        draw_heatmap(
            axis,
            matrix,
            title,
            percentage,
        )

        save_figure(
            figure,
            filename,
        )

def plot_activity_dashboard(
    rows: list[dict[str, str]],
) -> None:
    figure, axes = plt.subplots(
        2,
        2,
        figsize=(17, 11),
        layout="constrained",
    )

    figure.suptitle(
        "RiskBook | Market Activity and Execution Duration",
        fontsize=22,
        fontweight="bold",
        color=TEXT_COLOR,
    )

    for axis, specification in zip(axes.flat, FIGURES):
        metric, title, _, percentage = specification

        matrix = build_matrix(
            rows,
            metric,
        )

        draw_heatmap(
            axis,
            matrix,
            title,
            percentage,
        )

        axis.title.set_fontsize(14)

        axis.xaxis.label.set_fontsize(11)

        axis.yaxis.label.set_fontsize(11)

        axis.tick_params(labelsize=10)

    save_figure(
        figure,
        "market_activity_overview",
    )

def main() -> None:
    configure_style()

    rows = load_summary()

    print()
    print("RiskBook | Market Activity Heatmaps")
    print()

    print(f"Configurations: {len(rows)}")

    comparable = sum(
        int(row["comparable_pairs"])
        for row in rows
    )

    print(f"Comparable experiments: {comparable}")

    print()

    plot_individual_heatmaps(rows)

    plot_activity_dashboard(rows)

    print()
    print("All market activity figures generated successfully.")


if __name__ == "__main__":
    main()