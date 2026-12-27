"""Order size and paired implementation shortfall in the RiskBook size study."""
import argparse
import math
from pathlib import Path

import numpy as np
from plot_shortfall_baseline import COLORS, GREY, INK, MARKERS, NAMES, ROOT, interval, plt, read, select

SIZES = (100, 250, 500, 1000, 2500, 5000, 10000, 25000, 50000)


def summarize(rows, pairs):
    series = []
    for name in NAMES:
        data = [select(rows, "order_size", q, strategy=name) for q in SIZES]
        for r in data:
            if int(r["available_shortfall_count"]) != 100 or int(r["observations"]) != 100:
                raise ValueError("Expected 100 measurable orders")
            if not math.isclose(float(r["execution_contribution_bps_mean"]) +
                                float(r["opportunity_contribution_bps_mean"]),
                                interval(r)[0], abs_tol=1e-9):
                raise ValueError("Inconsistent shortfall")
        series.append(data)
    comparison = [select(pairs, "order_size", q, first="TWAP", second="POV") for q in SIZES]
    for twap, pov, r in zip(*series[1:], comparison):
        if int(r["available"]) != 100 or not math.isclose(
                interval(twap)[0] - interval(pov)[0], interval(r)[0], abs_tol=1e-9):
            raise ValueError("Inconsistent paired difference")
    return series, comparison


def plot(series, comparison):
    fig, (ax, gap) = plt.subplots(2, 1, figsize=(13, 8.6), sharex=True,
                                  height_ratios=(1.45, 1))
    fig.subplots_adjust(left=.095, right=.965, top=.79, bottom=.16, hspace=.32)
    fig.text(.5, .935, "Implementation shortfall by parent order size",
             ha="center", weight="bold", size=21)
    fig.text(.5, .875, "100 matched seeds per size  •  120 seconds  •  10% POV target",
             ha="center", color=GREY, size=12)
    for axis in (ax, gap):
        axis.set_xscale("log")
        axis.set_xlim(80, 65000)
        axis.minorticks_off()
        axis.spines[:].set_visible(False)
        axis.tick_params(length=0, pad=8)
        axis.grid(axis="y", linestyle="--", color="#cbd5e1", alpha=.7)
        axis.axvspan(math.sqrt(10000 * 25000), 65000, color="#eef3fa", zorder=-2)
    for name, color, marker, data in zip(NAMES, COLORS, MARKERS, series):
        m, lo, hi = np.array([interval(r) for r in data]).T
        ax.fill_between(SIZES, lo, hi, color=color, alpha=.105)
        ax.plot(SIZES, m, color=color, marker=marker, mec="white", ms=8, lw=2.2, label=name)
    ax.set(ylabel="Mean shortfall (bps)", ylim=(1, 8))
    ax.legend(loc="lower center", bbox_to_anchor=(.5, 1), ncol=3, frameon=False)
    ax.text(130, 6.92, "All three strategies completed every order\nthrough 10,000 shares.",
            color=GREY, va="top", linespacing=1.5)
    for q, row in zip(SIZES[-2:], series[2][-2:]):
        fill = float(row["mean_fill_rate"])
        ax.annotate(f"POV fill {fill:.1%}", (q, interval(row)[0]),
                    xytext=(-10 if q == 50000 else 0, -24), textcoords="offset points",
                    ha="center", color=COLORS[2], weight="bold", size=10)
    gap.axhline(0, color=GREY, ls="--", lw=1.3)
    gap.set(ylabel="TWAP − POV\nshortfall (bps)", ylim=(-2.65, 4.15))
    for q, row in zip(SIZES, comparison):
        mean, lo, hi = interval(row)
        color = COLORS[2] if mean > 0 else COLORS[1]
        gap.errorbar(q, mean, yerr=[[mean-lo], [hi-mean]], fmt="o", ms=6,
                     color=color, capsize=4, lw=1.6)
        gap.annotate(f"{mean:+.2f}", (q, hi if mean > 0 else lo),
                     xytext=(0, 8 if mean > 0 else -8), textcoords="offset points",
                     ha="center", va="bottom" if mean > 0 else "top",
                     color=color, weight="bold", size=10)
    gap.text(110, 2.72, "Positive favors POV", color=COLORS[2], weight="bold")
    gap.text(110, 1.62, "Negative favors TWAP", color=COLORS[1], weight="bold")
    gap.set_xticks(SIZES, [f"{q:,}" for q in SIZES])
    gap.set_xlabel("Parent order quantity in shares (log scale)", labelpad=10)
    fig.text(.5, .037, "Bands and whiskers show pointwise 95% Student’s t intervals. "
             "Shading marks sizes where POV completed no orders. Partial fills contribute to shortfall.",
             ha="center", size=10, color=GREY)
    return fig


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--directory", type=Path, default=ROOT/"build-clean-release"/"shortfall-analysis")
    parser.add_argument("--output-directory", type=Path, default=ROOT/"docs"/"figures")
    args = parser.parse_args()
    data = summarize(read(args.directory/"strategy_summary.csv"), read(args.directory/"pair_summary.csv"))
    if any(int(r["completed_count"]) != 100 for group in data[0] for r in group[:7]) or any(
            int(r["completed_count"]) for r in data[0][2][-2:]):
        raise ValueError("Completion pattern changed. Review annotations.")
    plt.rcParams.update({"font.size": 11, "text.color": INK, "axes.labelcolor": INK,
                         "xtick.color": GREY, "ytick.color": GREY, "svg.hashsalt": "riskbook"})
    fig = plot(*data)
    args.output_directory.mkdir(parents=True, exist_ok=True)
    for ext in ("png", "svg"):
        path = args.output_directory / f"shortfall_order_size.{ext}"
        fig.savefig(path, dpi=180, metadata={"Date": None} if ext == "svg" else {})
        print(path)
    plt.close(fig)


if __name__ == "__main__":
    main()
