"""Market activity and duration heatmaps for the RiskBook shortfall study."""
import argparse
from itertools import combinations, product
from pathlib import Path

import numpy as np
from matplotlib.colors import Normalize
from matplotlib.ticker import PercentFormatter

from plot_shortfall_baseline import GREY, INK, NAMES, ROOT, interval, plt, read

RATES = (10, 25, 50, 100, 200)
SECONDS = (15, 30, 60, 120, 240)
PAIRS = tuple(combinations(NAMES, 2))


def grid(rows, paired=False):
    result = {}
    for r in rows:
        if r["study"] != "market_activity":
            continue
        name = (r["first"], r["second"]) if paired else r["strategy"]
        key = (name, float(r["arrival_rate"]), float(r["execution_seconds"]))
        if key in result or int(r["parent_quantity"]) != 10000 or int(r["participation_bps"]) != 1000:
            raise ValueError(key)
        m, lo, hi = interval(r)
        n = int(r["available" if paired else "available_shortfall_count"])
        if not 1 <= n <= 100:
            raise ValueError(key)
        if not paired:
            fill = float(r["mean_fill_rate"])
            if int(r["observations"]) != 100 or not 0 <= fill <= 1:
                raise ValueError(key)
        result[key] = (m, n, lo <= 0 <= hi if paired else fill)
    if set(result) != set(product(PAIRS if paired else NAMES, RATES, SECONDS)):
        raise ValueError("Unexpected market activity grid")
    return result


def reconcile(data, pairs):
    for (pair, rate, duration), (mean, n, _) in pairs.items():
        a, b = (data[s, rate, duration] for s in pair)
        if not max(0, a[1]+b[1]-100) <= n <= min(a[1], b[1]):
            raise ValueError("Invalid joint sample size")
        if n == a[1] == b[1] and not np.isclose(mean, a[0]-b[0], atol=1e-9, rtol=0):
            raise ValueError("Unreconciled paired mean")


def panel(ax, data, name, metric):
    fill = metric == "fill"
    paired = metric == "paired"
    cmap, norm = {"fill": ("YlGnBu", Normalize(0, 1)),
                  "cost": ("Blues", Normalize(0, 7)),
                  "paired": ("RdBu", Normalize(-6, 6))}[metric]
    cells = [[data[name, r, d] for d in SECONDS] for r in RATES]
    values = np.array([[cell[2 if fill else 0] for cell in row] for row in cells])
    if values.min() < norm.vmin or values.max() > norm.vmax:
        raise ValueError("Extend color scale")
    image = ax.imshow(values, cmap=cmap, norm=norm, aspect="auto", interpolation="nearest")
    for i, j in product(range(5), repeat=2):
        v, n, flag = cells[i][j]
        label = f"{flag:.1%}" if fill else f"{v:+.2f}" if paired else f"{v:.2f}"
        if paired and flag:
            label += "*"
        rgb = np.array(image.cmap(norm(values[i, j]))[:3])
        luminance = np.dot(np.where(rgb <= .04045, rgb/12.92, ((rgb+.055)/1.055)**2.4),
                           [.2126, .7152, .0722])
        color = "white" if luminance < .19 else INK
        note = n < 100 and not fill
        ax.text(j, i-.13 if note else i, label, ha="center", va="center",
                color=color, weight="bold", size=11)
        if note:
            ax.text(j, i+.21, f"n={n}", ha="center", va="center", color=color, size=9)
    ax.set_xticks(range(5), SECONDS)
    ax.set_yticks(range(5), RATES)
    ax.set_xticks(np.arange(.5, 4), minor=True)
    ax.set_yticks(np.arange(.5, 4), minor=True)
    ax.grid(which="minor", color="white", linewidth=1.8)
    ax.tick_params(which="both", length=0, pad=6)
    ax.spines[:].set_visible(False)
    ax.set_title(" − ".join(name) if paired else name, pad=10, size=14, weight="bold")
    return image


def figure(data, paired=False):
    metrics = ["paired"] if paired else ["cost", "fill"]
    fig = plt.figure(figsize=(15, 6.1 if paired else 10))
    gs = fig.add_gridspec(len(metrics), 4, width_ratios=[1, 1, 1, .045],
                          left=.07, right=.93, top=.744 if paired else .825,
                          bottom=.235 if paired else .145, wspace=.24, hspace=.43)
    title = ("Paired shortfall differences by market activity and duration" if paired
             else "Implementation shortfall and fill rates by market activity")
    sub = ("Positive values favor the second strategy. Negative values favor the first." if paired
           else "10,000 shares per order  •  10% POV target  •  100 matched seeds per setting")
    fig.text(.5, .922 if paired else .945, title, ha="center", size=20, weight="bold")
    fig.text(.5, .85 if paired else .898, sub, ha="center", size=12, color=GREY)
    for i, metric in enumerate(metrics):
        for j, name in enumerate(PAIRS if paired else NAMES):
            ax = fig.add_subplot(gs[i, j])
            im = panel(ax, data, name, metric)
            if j == 0:
                ax.set_ylabel("Arrival rate (events/s)", labelpad=8)
            if i == len(metrics)-1:
                ax.set_xlabel("Execution duration (seconds)", labelpad=8)
        bar = fig.colorbar(im, cax=fig.add_subplot(gs[i, 3]))
        bar.outline.set_visible(False)
        bar.set_label({"cost": "Mean shortfall (bps)", "fill": "Mean fill rate",
                       "paired": "Mean difference (bps)"}[metric], labelpad=8)
        if metric == "fill":
            bar.ax.yaxis.set_major_formatter(PercentFormatter(1))
    note = ("* Pointwise 95% Student’s t interval includes zero. Each cell uses 100 measurable pairs unless labeled otherwise."
            if paired else "Shortfall includes partial fills and uses 100 observations unless labeled otherwise. Fill rates use all 100 orders per cell.")
    fig.text(.5, .037, note, ha="center", color=GREY, size=11)
    return fig


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--directory", type=Path, default=ROOT/"build-clean-release"/"shortfall-analysis")
    parser.add_argument("--output-directory", type=Path, default=ROOT/"docs"/"figures")
    args = parser.parse_args()
    data = grid(read(args.directory/"strategy_summary.csv"))
    pairs = grid(read(args.directory/"pair_summary.csv"), True)
    reconcile(data, pairs)
    args.output_directory.mkdir(parents=True, exist_ok=True)
    plt.rcParams.update({"font.size": 11, "text.color": INK, "axes.labelcolor": INK,
                         "xtick.color": GREY, "ytick.color": GREY, "svg.hashsalt": "riskbook"})
    for suffix, fig in (("activity", figure(data)), ("activity_pairs", figure(pairs, True))):
        for ext in ("png", "svg"):
            path = args.output_directory / f"shortfall_{suffix}.{ext}"
            fig.savefig(path, dpi=180, metadata={"Date": None} if ext == "svg" else {})
            print(path)
        plt.close(fig)


if __name__ == "__main__":
    main()
