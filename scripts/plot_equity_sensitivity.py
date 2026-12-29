"""Plot sampling effects and matched buy-minus-sell drawdown differences."""

import argparse
import csv
import math
from pathlib import Path

import numpy as np

from plot_equity_baseline import COLORS, MARKERS, NAMES, plt, save
from plot_equity_sizes import SIZES, panels

SECONDS = (.25, .5, 1, 2, 5, 10)


def read(path, sampling):
    data = {}
    with path.open(encoding="utf-8", newline="") as file:
        for row in csv.DictReader(file):
            if not sampling and row["metric"] != "max_drawdown_usd":
                continue
            x = float(row["seconds"]) if sampling else int(row["shares"])
            key = x, row["strategy"]
            fields = ("mean_gap_usd", "mean_drawdown_usd", "smaller_count") if sampling else (
                "buy_minus_sell", "buy_mean", "sell_mean", "p_holm")
            values = [float(row[k]) for k in (*fields, "ci95_low", "ci95_high")]
            if (key in data or int(row["pairs"]) != 100 or not all(map(math.isfinite, values))
                    or not values[-2] <= values[0] <= values[-1]):
                raise ValueError(f"Invalid comparison {key}")
            data[key] = values
    if set(data) != {(x, n) for x in (SECONDS if sampling else SIZES) for n in NAMES}:
        raise ValueError("Unexpected study coverage")
    for (x, name), v in data.items():
        if sampling:
            valid = (v[0] >= 0 and v[2].is_integer() and 0 <= v[2] <= 100
                     and math.isclose(v[0] + v[1], data[.25, name][1], abs_tol=1e-8))
        else:
            valid = 0 <= v[3] <= 1 and math.isclose(v[1] - v[2], v[0], abs_tol=1e-8)
        if not valid:
            raise ValueError(f"Inconsistent values for {name} at {x}")
    return data


def legend(fig, ax):
    fig.legend(*ax.get_legend_handles_labels(), loc="center", bbox_to_anchor=(.5, .79),
               ncol=3, frameon=False)


def sampling(data, out):
    fig, axes = panels("How sampling changes observed maximum drawdown",
                       "10,000-share buy orders   •   100 matched seeds   •   Reference interval of 0.25 seconds")
    for ax, title in zip(axes, ("Mean maximum drawdown (USD)", "Mean reduction from reference (USD)")):
        ax.set_title(title, pad=12)
        ax.set_xticks(range(6), [f"{x:g}" for x in SECONDS])
        ax.set_xlabel("Sampling interval in seconds (equally spaced settings)", labelpad=10)
        ax.grid(axis="y", ls="--", color="#d6dce4")
    for i, name in enumerate(NAMES):
        gap, mean, _, lo, hi = np.array([data[x, name] for x in SECONDS]).T
        style = dict(color=COLORS[i], marker=MARKERS[i], mec="white", ms=9, lw=2.3, label=name)
        axes[0].plot(range(6), mean, **style)
        axes[1].errorbar(np.arange(6) + (i - 1) * .065, gap, yerr=[gap-lo, hi-gap],
                         capsize=4, elinewidth=1.5, **style)
    legend(fig, axes[0])
    save(fig, out, "equity_sampling",
         "Whiskers show pointwise 95% paired t intervals. The finest grid can still miss peaks and troughs between samples.")


def sides(data, out):
    count = sum(v[3] < .05 for v in data.values())
    fig, axes = panels("Buy minus sell differences in maximum drawdown",
                       f"100 matched seeds per size   •   One-second sampling   •   {count} of 27 tests significant at 5% after Holm adjustment")
    for ax, sizes in zip(axes, (SIZES[:6], SIZES[6:])):
        ax.set_title(f"{sizes[0]:,} to {sizes[-1]:,} shares", pad=12)
        ax.set_xticks(range(len(sizes)), [f"{q:,}" for q in sizes])
        ax.set_xlabel("Parent order size (shares)", labelpad=10)
        ax.set_ylabel("Mean paired difference (USD)")
        ax.axhline(0, color="#475569", ls="--", lw=1.3)
        ax.grid(axis="y", color="#d6dce4", ls=":")
        ax.set_xlim(-.5, len(sizes)-.5)
        for i, name in enumerate(NAMES):
            mean, _, _, _, lo, hi = np.array([data[q, name] for q in sizes]).T
            ax.errorbar(np.arange(len(sizes)) + (i-1)*.21, mean, yerr=[mean-lo, hi-mean],
                        fmt=MARKERS[i], color=COLORS[i], ms=8, mec="white", capsize=4, label=name)
    legend(fig, axes[0])
    save(fig, out, "equity_sides",
         "Positive values indicate larger buy drawdowns. Panels use different scales. Pointwise 95% paired t intervals include partial fills and use available marks.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for field in ("sampling_csv", "side_csv", "output"):
        parser.add_argument(field, type=Path)
    args = parser.parse_args()
    grids = read(args.sampling_csv, True)
    contrasts = read(args.side_csv, False)
    for strategy in NAMES:
        if not math.isclose(grids[1, strategy][1], contrasts[10000, strategy][1], abs_tol=1e-8):
            raise ValueError("One-second buy baseline mismatch")
    args.output.mkdir(exist_ok=True, parents=True)
    plt.rcParams.update({"svg.hashsalt": "riskbook-sensitivity", "font.size": 11})
    sampling(grids, args.output)
    sides(contrasts, args.output)
