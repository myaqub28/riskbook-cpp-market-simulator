import matplotlib

matplotlib.use("Agg")

import matplotlib.pyplot as plt
import numpy as np

from matplotlib.ticker import PercentFormatter

from plot_execution_results import (
    GRID_COLOR,
    IMMEDIATE_COLOR,
    REFERENCE_COLOR,
    SAVINGS_COLOR,
    TEXT_COLOR,
    TWAP_COLOR,
    configure_style,
    save_figure,
)

from validate_order_size_sensitivity import (
    ORDER_SIZES,
    SUMMARY_FILE,
    load_csv,
    main as validate_sensitivity,
)

def load_sensitivity_data() -> dict[str, np.ndarray]:
    validate_sensitivity()

    rows = load_csv(SUMMARY_FILE)

    rows.sort(
        key=lambda row: int(row["parent_quantity"])
    )

    quantities = np.array(
        [int(row["parent_quantity"]) for row in rows]
    )

    if quantities.tolist() != list(ORDER_SIZES):
        raise ValueError("Unexpected order-size sequence")

    def numeric_column(name: str) -> np.ndarray:
        return np.array(
            [
                float(row[name])
                if row[name] != ""
                else np.nan
                for row in rows
            ],
            dtype=float,
        )

    experiments = numeric_column("experiments")

    return {
        "quantities": quantities,
        "comparable": numeric_column("comparable_pairs"),
        "win_rate": numeric_column("twap_win_rate"),
        "savings_bps": numeric_column("mean_savings_bps"),
        "savings_dollars": numeric_column("mean_savings_dollars"),
        "immediate_fill": numeric_column(
            "mean_immediate_fill_rate"
        ),
        "twap_fill": numeric_column(
            "mean_twap_fill_rate"
        ),
        "immediate_completion": numeric_column(
            "immediate_full_fills"
        ) / experiments,
        "twap_completion": numeric_column(
            "twap_full_fills"
        ) / experiments,
    }

def format_quantity_axis(
    axis,
    quantities: np.ndarray,
) -> None:
    axis.set_xscale("log")

    axis.set_xticks(quantities)

    axis.set_xticklabels(
        [
            f"{quantity:,}"
            for quantity in quantities
        ],
        rotation=35,
        ha="right",
    )

    axis.set_xlim(
        quantities.min() * 0.8,
        quantities.max() * 1.3,
    )

    axis.minorticks_off()

    axis.set_xlabel("Parent order quantity (shares, log scale)")

    axis.set_axisbelow(True)

    axis.grid(
        axis="y",
        linestyle="--",
        color=GRID_COLOR,
        alpha=0.6,
    )

def draw_win_rate(
    axis,
    data: dict[str, np.ndarray],
) -> None:
    quantities = data["quantities"]
    win_rate = data["win_rate"]

    available = np.isfinite(win_rate)

    axis.plot(
        quantities,
        win_rate,
        color=TWAP_COLOR,
        marker="o",
        markersize=7,
        linewidth=2.5,
        markeredgecolor="white",
        markeredgewidth=0.8,
    )

    for quantity, rate in zip(
        quantities[available],
        win_rate[available],
    ):
        axis.annotate(
            f"{rate:.0%}",
            (quantity, rate),
            xytext=(0, 10),
            textcoords="offset points",
            ha="center",
            fontsize=10,
            fontweight="bold",
            color=TEXT_COLOR,
        )

    for quantity in quantities[~available]:
        axis.text(
            quantity,
            0.50,
            "N/A",
            ha="center",
            va="center",
            fontsize=10,
            fontweight="bold",
            color=REFERENCE_COLOR,
        )

    axis.set_title(
        "TWAP win rate by order size",
        pad=14,
    )

    axis.set_ylabel("Win rate among comparable pairs")

    axis.set_ylim(0.0, 1.13)

    axis.set_yticks(
        np.arange(0.0, 1.01, 0.2)
    )

    axis.yaxis.set_major_formatter(
        PercentFormatter(xmax=1.0)
    )

    format_quantity_axis(axis, quantities)

    axis.text(
        0.03,
        0.06,
        "25,000 shares: 91 comparable pairs\n"
        "50,000 shares: no comparable pairs",
        transform=axis.transAxes,
        fontsize=9,
        color=REFERENCE_COLOR,
        va="bottom",
    )

def draw_savings_bps(
    axis,
    data: dict[str, np.ndarray],
) -> None:
    quantities = data["quantities"]
    savings = data["savings_bps"]

    available = np.isfinite(savings)

    axis.plot(
        quantities,
        savings,
        color=SAVINGS_COLOR,
        marker="o",
        markersize=7,
        linewidth=2.5,
        markeredgecolor="white",
        markeredgewidth=0.8,
    )

    for quantity, value in zip(
        quantities[available],
        savings[available],
    ):
        axis.annotate(
            f"{value:.2f}",
            (quantity, value),
            xytext=(0, 10),
            textcoords="offset points",
            ha="center",
            fontsize=10,
            fontweight="bold",
            color=TEXT_COLOR,
        )

    for quantity in quantities[~available]:
        axis.text(
            quantity,
            0.5,
            "N/A",
            transform=axis.get_xaxis_transform(),
            ha="center",
            va="center",
            fontsize=10,
            fontweight="bold",
            color=REFERENCE_COLOR,
        )

    axis.axhline(
        0.0,
        color=REFERENCE_COLOR,
        linestyle="--",
        linewidth=1.5,
        label="Equal execution cost",
    )

    axis.set_title(
        "Mean execution savings by order size",
        pad=14,
    )

    axis.set_ylabel("Mean TWAP savings (bps)")

    axis.set_ylim(
        min(0.0, np.nanmin(savings)) - 0.15,
        np.nanmax(savings) * 1.2,
    )

    format_quantity_axis(axis, quantities)

    axis.legend(
        loc="upper left",
        fontsize=9,
    )

def draw_liquidity_comparison(
    axis,
    data: dict[str, np.ndarray],
    completion: bool,
) -> None:
    quantities = data["quantities"]

    if completion:
        immediate = data["immediate_completion"]
        twap = data["twap_completion"]

        title = "Full order completion by order size"
        ylabel = "Fully completed parent orders"
    else:
        immediate = data["immediate_fill"]
        twap = data["twap_fill"]

        title = "Average fill rate by order size"
        ylabel = "Mean fraction of shares executed"

    positions = np.arange(len(quantities))

    width = 0.36

    axis.bar(
        positions - width / 2,
        immediate,
        width=width,
        color=IMMEDIATE_COLOR,
        label="Immediate",
    )

    axis.bar(
        positions + width / 2,
        twap,
        width=width,
        color=TWAP_COLOR,
        label="TWAP",
    )

    for position, rate in zip(positions, immediate):
        if rate < 1.0:
            axis.annotate(
                f"{rate:.2%}",
                (position - width / 2, rate),
                xytext=(-5, 7),
                textcoords="offset points",
                ha="center",
                fontsize=8,
                fontweight="bold",
                color=TEXT_COLOR,
                bbox={
                    "facecolor": "white",
                    "edgecolor": "none",
                    "alpha": 0.95,
                    "pad": 1.0,
                },
            )

    axis.set_xticks(
        positions,
        labels=[
            f"{quantity:,}"
            for quantity in quantities
        ],
        rotation=35,
        ha="right",
    )

    axis.set_title(title, pad=14)

    axis.set_xlabel("Parent order quantity (shares)")

    axis.set_ylabel(ylabel)

    axis.set_ylim(0.0, 1.20)

    axis.set_yticks(
        np.arange(0.0, 1.01, 0.2)
    )

    axis.yaxis.set_major_formatter(
        PercentFormatter(xmax=1.0)
    )

    axis.set_axisbelow(True)

    axis.grid(
        axis="y",
        linestyle="--",
        color=GRID_COLOR,
        alpha=0.6,
    )

    axis.legend(
        loc="upper left",
        ncol=2,
        fontsize=9,
    )

def plot_individual_figures(
    data: dict[str, np.ndarray],
) -> None:
    figure, axis = plt.subplots(
        figsize=(10, 6),
        layout="constrained",
    )

    draw_win_rate(axis, data)

    save_figure(
        figure,
        "order_size_win_rate",
    )

    figure, axis = plt.subplots(
        figsize=(10, 6),
        layout="constrained",
    )

    draw_savings_bps(axis, data)

    save_figure(
        figure,
        "order_size_savings_bps",
    )

    figure, axis = plt.subplots(
        figsize=(11, 6),
        layout="constrained",
    )

    draw_liquidity_comparison(
        axis,
        data,
        completion=False,
    )

    save_figure(
        figure,
        "order_size_fill_rates",
    )

    figure, axis = plt.subplots(
        figsize=(11, 6),
        layout="constrained",
    )

    draw_liquidity_comparison(
        axis,
        data,
        completion=True,
    )

    save_figure(
        figure,
        "order_size_completion_rates",
    )

def plot_sensitivity_dashboard(
    data: dict[str, np.ndarray],
) -> None:
    figure, axes = plt.subplots(
        2,
        2,
        figsize=(17, 11),
        layout="constrained",
    )

    figure.suptitle(
        "RiskBook | Order Size Sensitivity Analysis",
        fontsize=23,
        fontweight="bold",
        color=TEXT_COLOR,
    )

    draw_win_rate(
        axes[0, 0],
        data,
    )

    draw_savings_bps(
        axes[0, 1],
        data,
    )

    draw_liquidity_comparison(
        axes[1, 0],
        data,
        completion=False,
    )

    draw_liquidity_comparison(
        axes[1, 1],
        data,
        completion=True,
    )

    for axis in axes.flat:
        axis.title.set_fontsize(14)
        axis.xaxis.label.set_fontsize(11)
        axis.yaxis.label.set_fontsize(11)
        axis.tick_params(labelsize=10)

    save_figure(
        figure,
        "order_size_sensitivity_overview",
    )

def main() -> None:
    configure_style()

    data = load_sensitivity_data()

    print()
    print("RiskBook | Order Size Sensitivity Figures")
    print()

    print(f"Order sizes: {len(data['quantities'])}")

    print(
        f"Comparable observations: "
        f"{int(np.sum(data['comparable']))}"
    )

    print()

    plot_individual_figures(data)

    plot_sensitivity_dashboard(data)

    print()
    print("All sensitivity figures generated successfully.")


if __name__ == "__main__":
    main()