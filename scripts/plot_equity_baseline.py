"""Render the 10,000-share buy baseline and seed-paired drawdown contrasts."""

import argparse
import csv
from itertools import combinations
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np
from matplotlib.ticker import StrMethodFormatter

import validate_equity as validation
from robust_equity import estimate

NAMES = validation.STRATEGIES
COLORS = ("#475569", "#0f766e", "#1d4ed8")
MARKERS = ("s", "D", "o")
INK, MUTED = "#111827", "#475569"


def inputs(directory, robustness):
    validation.validate(directory, 100, 120, "buy", 10000)
    paths = {name: [] for name in NAMES}
    for row in validation.read(directory / "equity.csv", validation.HISTORY):
        if row["sample_index"] > 0:
            if row["drawdown_cents"] is None:
                raise ValueError("Baseline plot requires complete marks")
            paths[row["strategy"]].append((float(row["position"]), float(row["drawdown_cents"] / 100)))
    arrays = [np.asarray(paths[name]).reshape(100, 121, 2) for name in NAMES]
    if any(np.any(a[:, -1, 0] != 10000) for a in arrays):
        raise ValueError("Incomplete baseline order")
    maxima = [a[:, :, 1].max(axis=1) for a in arrays]
    with robustness.open(encoding="utf-8", newline="") as stream:
        rows = [r for r in csv.DictReader(stream) if
                (r["side"], r["shares"], r["subset"]) == ("buy", "10000", "all")]
    if len(rows) != 3:
        raise ValueError("Expected three matched baseline comparisons")
    contrasts = []
    for i, j in combinations(range(3), 2):
        row, = [r for r in rows if (r["first"], r["second"]) == (NAMES[i], NAMES[j])]
        stats = estimate(maxima[i] - maxima[j])
        if int(row["pairs"]) != 100 or any(
            not np.isclose(float(row[k]), value, atol=1e-8, rtol=0)
            for k, value in stats.items()
        ):
            raise ValueError("Robustness results disagree with baseline paths")
        contrasts.append((i, j, stats))
    return arrays, maxima, contrasts


def layout(title, subtitle, widths):
    fig, axes = plt.subplots(1, 2, figsize=(14, 6), gridspec_kw={"width_ratios": widths})
    fig.subplots_adjust(left=.095, right=.97, top=.70, bottom=.21, wspace=.40)
    fig.text(.5, .91, title, ha="center", weight="bold", size=21, color=INK)
    fig.text(.5, .835, subtitle, ha="center", size=12, color=MUTED)
    for ax in axes:
        ax.set_axisbelow(True)
        ax.tick_params(length=0, pad=7, colors=MUTED)
        ax.spines[:].set_visible(False)
    return fig, axes


def save(fig, output, stem, note):
    fig.text(.5, .045, note, ha="center", size=10.5, color=MUTED)
    fig.savefig(output / (stem + ".png"), dpi=180)
    fig.savefig(output / (stem + ".svg"), metadata={"Date": None})
    plt.close(fig)


def trajectories(arrays, output):
    fig, (left, right) = layout(
        "Inventory and drawdown during execution",
        "10,000-share buy orders   •   $2 million opening cash   •   100 matched seeds   •   One-second sampling",
        (1, 1))
    for ax, title in zip((left, right), ("Mean inventory (shares)", "Mean drawdown (USD)")):
        ax.set_title(title, pad=12)
        ax.grid(axis="y", linestyle="--", color="#d6dce4")
        ax.set(xlim=(0, 120), xticks=np.arange(0, 121, 20), xlabel="Seconds since execution began")
        ax.yaxis.set_major_formatter(StrMethodFormatter("{x:,.0f}"))
    left.set_ylim(-350, 10800)
    right.set_ylim(0, 1.08 * max(a[:, :, 1].mean(axis=0).max() for a in arrays))
    for i, values in enumerate(arrays):
        inventory, loss = values.mean(axis=0).T
        style = dict(color=COLORS[i], lw=2.3, label=NAMES[i], marker=MARKERS[i],
                     markersize=5, markevery=(i * 3, 10))
        left.step(range(121), inventory, where="post", **style)
        right.plot(range(121), loss, **style)
    fig.legend(*left.get_legend_handles_labels(), loc="center", bbox_to_anchor=(.5, .775),
               ncol=3, frameon=False)
    save(fig, output, "equity_baseline_paths",
         "Time zero includes opening trades. Each path uses its own running equity peak before averaging. All orders completed.")


def comparison(maxima, contrasts, output):
    fig, (left, right) = layout(
        "Maximum drawdown for 10,000-share buy orders",
        "100 matched seeds   •   One-second sampling   •   Pointwise 95% bootstrap intervals",
        (1, 1.1))
    for ax, title in zip((left, right), ("Mean maximum drawdown", "Mean paired difference")):
        ax.set_title(title, pad=18)
        ax.grid(axis="x", linestyle="--", color="#d6dce4")
        ax.set(ylim=(2.5, -.5), xlabel="USD")
    left.set_yticks(range(3), NAMES)
    right.set_yticks(range(3), [f"{NAMES[i]} − {NAMES[j]}" for i, j, _ in contrasts])
    right.axvline(0, color=MUTED, lw=1.3)
    for ax, series in ((left, [(i, estimate(x)) for i, x in enumerate(maxima)]),
                       (right, [(j if s["mean_usd"] > 0 else i, s) for i, j, s in contrasts])):
        for y, (i, stats) in enumerate(series):
            m = stats["mean_usd"]
            lo, hi = stats["bootstrap_low"], stats["bootstrap_high"]
            ax.errorbar(m, y, xerr=[[m-lo], [hi-m]], color=COLORS[i], fmt=MARKERS[i],
                        markersize=9, markeredgecolor="white", lw=2, capsize=6)
            label = f"{m:.2f}" if ax is left else f"{m:+.2f}"
            ax.annotate(label, (m, y), xytext=(0, 15), textcoords="offset points",
                        ha="center", color=COLORS[i], weight="bold")
        ax.margins(x=.20)
    save(fig, output, "equity_baseline_drawdown",
         "Both panels use 10,000 seed resamples. Positive differences indicate a smaller mean maximum drawdown for the second strategy.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("baseline", "robustness", "output"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    plt.rcParams.update({"font.size": 11, "axes.titleweight": "bold", "axes.titlecolor": INK,
                         "axes.labelcolor": INK, "axes.labelpad": 9, "svg.hashsalt": "riskbook"})
    arrays, maxima, contrasts = inputs(args.baseline, args.robustness)
    args.output.mkdir(parents=True, exist_ok=True)
    trajectories(arrays, args.output)
    comparison(maxima, contrasts, args.output)
