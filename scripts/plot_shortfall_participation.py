"""POV participation and completion boundary for 10,000-share parent orders."""
import argparse
import math
from pathlib import Path

from plot_shortfall_baseline import COLORS, GREY, INK, ROOT, interval, plt, read
from matplotlib.ticker import PercentFormatter

BLUE, TEAL = COLORS[2], COLORS[1]
TARGETS = [100, 250, 500, 600, 650, 750, 1000, 1500, 2500]


def series(rows, study, **filters):
    data = sorted((r for r in rows if r["study"] == study and
                   all(r[k] == v for k, v in filters.items())),
                  key=lambda r: int(r["participation_bps"]))
    expected = TARGETS if study == "participation" else list(range(600, 751, 10))
    if [int(r["participation_bps"]) for r in data] != expected:
        raise ValueError(f"Unexpected targets for {study} {filters}")
    for r in data:
        if (int(r["parent_quantity"]), float(r["execution_seconds"]),
                float(r["arrival_rate"])) != (10000, 120, 100):
            raise ValueError("Unexpected market configuration")
        if int(r.get("available", r.get("available_shortfall_count"))) != 100:
            raise ValueError("Expected 100 measurable observations")
    return data


def layout(title, subtitle, footer, labels, xlabel):
    fig, axes = plt.subplots(2, 1, figsize=(13, 8), sharex=True)
    fig.subplots_adjust(left=.095, right=.965, top=.797, bottom=.158, hspace=.30)
    fig.text(.5, .935, title, size=21, weight="bold", ha="center")
    fig.text(.5, .88, subtitle, size=12, color=GREY, ha="center")
    fig.text(.5, .038, footer, color=GREY, size=10, ha="center")
    for ax in axes:
        ax.spines[:].set_visible(False)
        ax.tick_params(length=0, pad=7)
        ax.grid(axis="y", color="#cbd5e1", ls="--", alpha=.7)
        ax.set_axisbelow(True)
    axes[1].set_xticks(range(len(labels)), labels)
    axes[1].set_xlabel(xlabel, labelpad=9)
    axes[1].set_xlim(-.45, len(labels)-.55)
    return fig, axes[0], axes[1]


def completion(ax, rows):
    rates = [float(r["completion_probability"]) for r in rows]
    fill = [float(r["mean_fill_rate"]) for r in rows]
    if any(not 0 <= p <= f + 1e-10 or f > 1 for p, f in zip(rates, fill)):
        raise ValueError("Invalid completion or fill rate")
    ax.bar(range(len(rows)), rates, width=.58, color="#b5d0fa",
           label="Fully completed orders")
    ax.plot(fill, "o-", color=BLUE, lw=2.3, ms=7, mec="white", label="Mean share filled")
    ax.set(ylim=(0, 1.09), ylabel="Execution rate")
    ax.yaxis.set_major_formatter(PercentFormatter(1))
    ax.legend(loc="lower center", bbox_to_anchor=(.5,1.005), ncol=2, framealpha=1, edgecolor="white")


def errors(ax, rows, color):
    means, lo, hi = zip(*(interval(r) for r in rows))
    ax.errorbar(range(len(rows)), means, yerr=([m-l for m, l in zip(means, lo)],
                [h-m for m, h in zip(means, hi)]), fmt="o-", lw=2.2, elinewidth=1.4,
                color=color, capsize=4, ms=7, mec="white")


def participation(rows):
    pov = series(rows, "participation", strategy="POV")
    fig, top, bottom = layout("POV shortfall and execution by participation target",
        "10,000 shares per order  •  120 seconds  •  100 matched seeds per target",
        "Whiskers show pointwise 95% Student’s t intervals. Mean shortfall includes partially filled orders.",
        [f"{v/100:g}%" for v in TARGETS], "POV target as a share of external volume (equally spaced settings)")
    errors(top, pov, BLUE)
    for s, color, style in (("TWAP", TEAL, "--"), ("Immediate", GREY, ":")):
        ref = [interval(r)[0] for r in series(rows, "participation", strategy=s)]
        top.plot(ref, color=color, ls=style, lw=2)
        top.text(.02, ref[0]+.12, s, color=color, weight="bold")
    top.set(ylim=(0, 5.95), ylabel="Mean shortfall (bps)")
    top.text(7.25, 4.80, "POV", color=BLUE, weight="bold", ha="center")
    completion(bottom, pov)
    return fig


def boundary(rows, pairs):
    pov = series(rows, "boundary", strategy="POV")
    paired = series(pairs, "boundary", first="TWAP", second="POV")
    twap = series(rows, "boundary", strategy="TWAP")
    for a, b, p in zip(twap, pov, paired):
        if not math.isclose(interval(a)[0]-interval(b)[0], interval(p)[0], abs_tol=1e-9):
            raise ValueError("Unreconciled paired comparison")
    first = next(r for r in pov if int(r["completed_count"]) == 100)
    target = int(first["participation_bps"])/100
    fig, top, bottom = layout("POV completion near the participation boundary",
        f"{target:g}% was the lowest tested target at which POV completed all 100 orders of 10,000 shares.",
        "Each target uses 100 matched pairs, including partial fills. Whiskers show pointwise 95% Student’s t intervals.",
        [f"{v/100:.1f}%" for v in range(600,751,10)], "POV target as a share of external volume")
    completion(top, pov)
    for i, r in enumerate(pov):
        n = int(r["completed_count"])
        if 0 < n < 100:
            top.text(i, n/200 if n >= 20 else n/100+.06, f"{n}%", ha="center",
                     va="center", weight="bold", fontsize=10)
    bottom.axhline(0, color=GREY, ls="--", lw=1.3)
    errors(bottom, paired, TEAL)
    bottom.set(ylabel="TWAP − POV\nshortfall (bps)", ylim=(-.15,.25))
    bottom.text(12, .16, "Positive favors POV", color=BLUE, ha="center", weight="bold")
    bottom.text(2, -.10, "Negative favors TWAP", color=TEAL, ha="center", weight="bold")
    return fig


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--directory", type=Path, default=ROOT/"build-clean-release"/"shortfall-analysis")
    parser.add_argument("--output-directory", type=Path, default=ROOT/"docs"/"figures")
    args = parser.parse_args()
    plt.rcParams.update({"font.size": 11, "text.color": INK, "axes.labelcolor": INK,
                         "xtick.color": GREY, "ytick.color": GREY, "svg.hashsalt": "riskbook"})
    rows = read(args.directory/"strategy_summary.csv")
    pairs = read(args.directory/"pair_summary.csv")
    args.output_directory.mkdir(parents=True, exist_ok=True)
    for name, fig in (("participation", participation(rows)), ("boundary", boundary(rows, pairs))):
        for ext in ("png", "svg"):
            path = args.output_directory / f"shortfall_{name}.{ext}"
            fig.savefig(path, dpi=180, metadata={"Date": None} if ext == "svg" else {})
            print(path)
        plt.close(fig)


if __name__ == "__main__":
    main()
