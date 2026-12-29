"""Plot observed drawdown and inventory exposure across both order-size studies."""

import argparse
import csv
from pathlib import Path

from plot_equity_baseline import COLORS, INK, MARKERS, MUTED, NAMES, plt, save
from run_equity_sizes import SIZES
import numpy as np
from matplotlib.ticker import NullLocator, StrMethodFormatter

SIDES = ("buy", "sell")


def load(folder):
    groups = {(s, q, n): {} for s in SIDES for q in SIZES for n in NAMES}
    with (folder / "paths.csv").open(encoding="utf-8", newline="") as stream:
        for r in csv.DictReader(stream):
            q = int(r["shares"])
            group = groups[r["side"], q, r["strategy"]]
            seed = int(r["seed"])
            fill = 100 * int(r["executed"]) / q
            exposure = 100 * int(r["share_seconds"]) / (120 * q)
            dd = float(r["max_drawdown_usd"])
            if seed in group or not (0 <= exposure <= fill <= 100 and np.isfinite(dd) and dd >= 0):
                raise ValueError("Invalid path or duplicate seed")
            group[seed] = (dd, exposure, fill, int(r["missing"]) > 0, fill == 100)
    seeds = set(next(iter(groups.values())))
    if len(seeds) != 100 or any(set(g) != seeds for g in groups.values()):
        raise ValueError("Expected 100 matched seeds per group")
    data = {}
    with (folder / "exposure.csv").open(encoding="utf-8", newline="") as stream:
        for r in csv.DictReader(stream):
            key = (r["side"], int(r["shares"]), r["strategy"])
            values = np.array(list(groups[key].values()))
            means = values[:, :3].mean(axis=0)
            counts = values[:, 3:].sum(axis=0)
            if (key in data or int(r["seeds"]) != 100 or
                    not np.allclose(means, [float(r[k]) for k in
                        ("max_drawdown_usd", "exposure_pct", "fill_pct")], rtol=0, atol=1e-8) or
                    list(counts) != [int(r["paths_with_gaps"]), int(r["completed"])]):
                raise ValueError(f"Summary mismatch for {key}")
            data[key] = (*means, *counts)
    if data.keys() != groups.keys():
        raise ValueError("Incomplete summary")
    return data


def panels(title, subtitle):
    fig, axes = plt.subplots(1, 2, figsize=(15, 7))
    fig.subplots_adjust(left=.075, right=.97, top=.705, bottom=.20, wspace=.23)
    fig.text(.5, .92, title, ha="center", weight="bold", size=21, color=INK)
    fig.text(.5, .855, subtitle, ha="center", size=12, color=MUTED)
    for ax, side in zip(axes, SIDES):
        ax.set_title(side.capitalize() + " orders", pad=13, weight="bold", color=INK)
        ax.set_axisbelow(True)
        ax.tick_params(length=0, pad=7, colors=MUTED)
        ax.spines[:].set_visible(False)
    return fig, axes


def drawdowns(data, output):
    fig, axes = panels("Observed maximum drawdown by parent order size",
                       "100 matched seeds per size and side   •   120 seconds   •   One-second sampling")
    for ax, side in zip(axes, SIDES):
        ax.set(xscale="log", yscale="log", xlabel="Parent order size (shares, log scale)")
        ax.set_xticks(SIZES, [f"{q:,}" for q in SIZES], rotation=30)
        ax.set_yticks([3, 10, 30, 100, 300, 1000, 3000])
        ax.yaxis.set_major_formatter(StrMethodFormatter("${x:,.0f}"))
        ax.yaxis.set_minor_locator(NullLocator())
        ax.xaxis.set_minor_locator(NullLocator())
        ax.grid(axis="y", linestyle="--", color="#d6dce4")
        for name, color, marker in zip(NAMES, COLORS, MARKERS):
            rows = [data[side, q, name] for q in SIZES]
            if min(r[0] for r in rows) <= 0:
                raise ValueError("Log scale requires positive mean drawdowns")
            ax.plot(SIZES, [r[0] for r in rows], color=color, marker=marker,
                    lw=2.4, ms=8, mec="white", label=name)
            for q, (dd, _, _, gaps, _) in zip(SIZES, rows):
                if gaps:
                    ax.annotate(f"{gaps:.0f} gaps", (q, dd), xytext=(-4, 13 if q == 25000 else -20),
                                textcoords="offset points", ha="center", fontsize=9, color=color)
        ax.set_xlim(80, 75000)
        ax.set_ylim(2, 6500)
    axes[0].set_ylabel("Mean maximum drawdown (USD, log scale)")
    fig.legend(*axes[0].get_legend_handles_labels(), loc="center", bbox_to_anchor=(.5, .79),
               ncol=3, frameon=False)
    save(fig, output, "equity_sizes_drawdown",
         "Gap labels count Immediate paths with missing valuations. Drawdowns use available marks. Partial fills are included.")


def exposure(data, output):
    fig, axes = panels("Inventory exposure and final fills for larger orders",
                       "Both measures use the full parent quantity   •   100 matched seeds per setting")
    fig.subplots_adjust(left=.11, right=.99, wspace=.31)
    for ax, side in zip(axes, SIDES):
        labels = []
        for i, q in enumerate((25000, 50000)):
            for j, (name, color) in enumerate(zip(NAMES, COLORS)):
                y = 4 * i + j
                _, held, filled, _, _ = data[side, q, name]
                labels.append(f"{q//1000}k   {name}")
                ax.barh(y, filled, height=.51, color=color, alpha=.23)
                ax.barh(y, held, height=.51, color=color)
                ax.text(102, y, f"{held:.1f}%  /  {filled:.1f}%", va="center",
                        weight="bold", size=9.5, color=color)
        ax.axhline(3, color="#d6dce4")
        ax.set_yticks([0, 1, 2, 4, 5, 6], labels)
        ax.set(xlim=(0, 146), ylim=(6.65, -.65), xticks=range(0, 101, 25))
        ax.xaxis.set_major_formatter(StrMethodFormatter("{x:.0f}%"))
        ax.grid(axis="x", linestyle="--", color="#d6dce4")
    fig.text(.5, .785, "Solid bar = mean inventory over 120 seconds     /     Full bar = mean final fill",
             ha="center", color=INK, weight="bold")
    save(fig, output, "equity_sizes_exposure",
         "Inventory uses absolute shares held, weighted by time. A fill at the final instant adds no holding time.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("exposure_directory", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    data = load(args.exposure_directory)
    args.output.mkdir(exist_ok=True, parents=True)
    plt.rcParams.update({"svg.hashsalt": "riskbook-sizes", "font.size": 11})
    drawdowns(data, args.output)
    exposure(data, args.output)
