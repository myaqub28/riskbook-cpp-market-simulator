"""Summarize observed portfolio risk and matched comparison coverage."""

import argparse
import csv
from itertools import combinations
from pathlib import Path
from tempfile import TemporaryDirectory

import numpy as np
from matplotlib.patches import Rectangle

import robust_equity
from plot_equity_baseline import COLORS, INK, MARKERS, MUTED, NAMES, plt, save
from plot_equity_sizes import load, SIZES
from plot_equity_sensitivity import read, SECONDS


def checked(folder, source):
    with TemporaryDirectory() as tmp:
        regenerated = Path(tmp) / "verified.csv"
        robust_equity.run(folder, regenerated)
        if regenerated.read_text() != source.read_text():
            raise ValueError("Robustness CSV differs from recomputed results")
    with source.open(newline="", encoding="utf-8") as stream:
        return {(r["side"], int(r["shares"]), r["first"], r["second"], r["subset"]): r
                for r in csv.DictReader(stream)}


def matrix(rows, output):
    fig, ax = plt.subplots(figsize=(15, 7))
    fig.subplots_adjust(left=.20, right=.98, bottom=.22, top=.73)
    ax.set(xlim=(0, 9), ylim=(6.35, 0))
    ax.axis("off")
    fig.text(.5, .91, "Which strategy had lower observed maximum drawdown?",
             ha="center", size=21, weight="bold", color=INK)
    count = sum(float(r["p_holm"]) < .05 for r in rows.values() if r["subset"] == "all")
    fig.text(.5, .84, f"{count} of 54 paired comparisons significant after Holm adjustment at 5%   •   100 seeds per comparison",
             ha="center", color=MUTED, size=13)
    for x, size in enumerate(SIZES):
        ax.text(x+.5, -.26, f"{size:,}", ha="center", color=MUTED)
    ax.text(-.12, -.26, "Parent shares", ha="right", color=MUTED)
    for i, side in enumerate(("buy", "sell")):
        for j, (a, b) in enumerate(combinations(NAMES, 2)):
            y = i*3.35 + j
            ax.text(-.12, y+.5, f"{side.title()}   ·   {a} vs {b}", ha="right", va="center",
                    weight="bold", color=INK)
            for x, size in enumerate(SIZES):
                key = side, size, a, b
                r = rows[key + ("all",)]
                significant = float(r["p_holm"]) < .05
                name = a if float(r["mean_usd"]) < 0 else b
                color = COLORS[NAMES.index(name)] if significant else "#e2e8f0"
                ax.add_patch(Rectangle((x+.015, y+.025), .97, .95, color=color))
                ax.text(x+.5, y+.34, name if significant else "Unclear", weight="bold",
                        ha="center", va="center", color="white" if significant else INK)
                counts = [rows[key + (s,)]["pairs"] for s in ("jointly_completed", "gap_free")]
                ax.text(x+.5, y+.71, " / ".join(counts), size=10, ha="center", va="center",
                        color="white" if significant else MUTED)
    fig.text(.5, .138, "Counts below each result show jointly completed pairs / pairs without valuation gaps, each out of 100.",
             ha="center", weight="bold", color=INK)
    save(fig, output, "equity_robustness",
         "Tests use all pairs and available marks. Unclear means the adjusted test did not detect a difference. Lower drawdown can reflect smaller fills.")


def overview(data, grids, sides, output):
    for (size, name), row in sides.items():
        for side, value in zip(("buy", "sell"), row[1:3]):
            if not np.isclose(data[side, size, name][0], value, atol=1e-8, rtol=0):
                raise ValueError("Side comparison disagrees with exposure summary")
    fig, axes = plt.subplots(2, 2, figsize=(15, 10))
    fig.subplots_adjust(left=.105, right=.965, top=.785, bottom=.135, wspace=.32, hspace=.55)
    fig.text(.06, .925, "RiskBook   |   Portfolio drawdown and execution", size=24, weight="bold", color=INK)
    fig.text(.06, .873, "120-second simulations   •   100 matched seeds per setting   •   One-second sampling unless varied",
             size=13, color=MUTED)
    titles = ("10,000-share buys   |   Mean maximum drawdown", "50,000-share buys   |   Mean final fill",
              "10,000-share buys   |   Sampling sensitivity", "Buy minus sell   |   Mean maximum drawdown")
    for ax, title in zip(axes.flat, titles):
        ax.set_title(title, loc="left", pad=15, weight="bold", color=INK, size=14)
        ax.spines[:].set_visible(False)
        ax.tick_params(length=0, pad=7, colors=MUTED)
        ax.set_axisbelow(True)
    for ax, size, field, limit in zip(axes[0], (10000, 50000), (0, 2), (940, 125)):
        for i, name in enumerate(NAMES):
            v = data["buy", size, name][field]
            ax.barh(i, v, height=.48, color=COLORS[i])
            ax.text(v+.02*limit, i, f"${v:.2f}" if field == 0 else f"{v:.1f}%",
                    va="center", color=COLORS[i], weight="bold")
        ax.set_yticks(range(3), NAMES)
        ax.set(xlim=(0, limit), ylim=(2.55, -.55), xticks=[])
    left, right = axes[1]
    for i, name in enumerate(NAMES):
        means = [grids[t, name][1] for t in SECONDS]
        if not np.isclose(means[2], data["buy", 10000, name][0], atol=1e-8, rtol=0):
            raise ValueError("Sampling baseline mismatch")
        left.plot(range(6), means, color=COLORS[i], marker=MARKERS[i], lw=2.4, ms=7)
        v, _, _, _, lo, hi = sides[10000, name]
        right.errorbar(v, i, xerr=[[v-lo], [hi-v]], fmt=MARKERS[i], color=COLORS[i],
                       capsize=6, ms=9, lw=2)
    left.set_xticks(range(6), [f"{t:g}" for t in SECONDS])
    left.set(xlabel="Sampling interval (seconds, equally spaced settings)", ylabel="Mean maximum drawdown (USD)")
    left.grid(axis="y", color="#e2e8f0")
    right.set_yticks(range(3), NAMES)
    right.set(ylim=(2.55, -.55), xlabel="10,000 shares, paired difference (USD)")
    right.axvline(0, ls="--", color=MUTED)
    n = sum(v[3] < .05 for v in sides.values())
    fig.text(.5, .065, f"Whiskers show pointwise 95% paired t intervals. Across all sizes, {n} of 27 buy−sell tests were significant after Holm adjustment at 5%.",
             color=MUTED, ha="center")
    save(fig, output, "equity_overview",
         "Partial fills contribute to measured risk. Drawdowns use available valuations and can miss declines between samples.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for field in ("exposure", "robustness", "sampling", "sides", "output"):
        parser.add_argument(field, type=Path)
    args = parser.parse_args()
    plt.rcParams.update({"svg.hashsalt": "riskbook-overview", "font.size": 11})
    args.output.mkdir(exist_ok=True, parents=True)
    rows = checked(args.exposure, args.robustness)
    overview(load(args.exposure), read(args.sampling, True), read(args.sides, False), args.output)
    matrix(rows, args.output)
