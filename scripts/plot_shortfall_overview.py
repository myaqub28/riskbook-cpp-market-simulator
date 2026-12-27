"""Consolidated RiskBook shortfall results from matched simulation summaries."""
import argparse
from pathlib import Path

from plot_shortfall_baseline import COLORS, GREY, INK, MARKERS, NAMES, ROOT, interval, plt, read, select
from plot_shortfall_benchmarks import prepare as benchmark_data
from plot_shortfall_selection import prepare as boundary_data


def overview(directory):
    rows = read(directory / "strategy_summary.csv")
    counts, changed, large = benchmark_data(read(directory / "benchmark_summary.csv"))
    boundary = boundary_data(directory)
    baseline = [select(rows, "baseline", 10000, strategy=s) for s in NAMES]
    if any(int(r["completed_count"]) != 100 or int(r["observations"]) != 100 for r in baseline):
        raise ValueError("Review baseline completion")
    if sum(int(r["observations"]) for r in rows) != 18000:
        raise ValueError("Unexpected study coverage")
    if any(int(r["common_count"]) != 100 for r in large.values()):
        raise ValueError("Check large-order coverage")
    fig, ((a, b), (c, d)) = plt.subplots(2, 2, figsize=(15, 10))
    fig.subplots_adjust(left=.103, right=.96, top=.815, bottom=.154,
                        wspace=.36, hspace=.73)
    fig.text(.055, .948, "RiskBook  |  Implementation shortfall", size=24, weight="bold")
    fig.text(.055, .901, "Five simulation studies   •   18,000 buy-side observations   •   100 matched seeds per setting",
             size=13, color=GREY)
    for ax in (a, b, c, d):
        ax.spines[:].set_visible(False)
        ax.tick_params(length=0, pad=7)
        ax.set_axisbelow(True)
        ax.grid(axis="y" if ax is b else "x", color="#dbe3ed", ls="--")
    def heading(ax, title, note):
        ax.text(0, 1.18, title, transform=ax.transAxes, weight="bold", size=15)
        ax.text(0, 1.055, note, transform=ax.transAxes, color=GREY, size=10.5)
    heading(a, "10,000 shares  |  Baseline shortfall",
            "Every order completed. Whiskers show pointwise 95% Student’s t intervals.")
    heading(c, "50,000 shares  |  Shortfall and fill",
            "Labels show mean shortfall in bps and the mean share of each order filled.")
    for i, name in enumerate(NAMES):
        y = 2-i
        m, low, high = interval(baseline[i])
        a.errorbar(m, y, xerr=[[m-low], [high-m]], color=COLORS[i], fmt=MARKERS[i],
                   capsize=5, lw=2, ms=9, mec="white")
        a.text(high+.085, y, f"{m:.2f}", color=COLORS[i], va="center", weight="bold")
        total = float(large[name]["reported_bps"])
        fill = float(large[name]["common_fill"])
        c.barh(y, total, height=.39, color=COLORS[i])
        c.text(total+.12, y, f"{total:.2f}  ·  {fill:.1%} filled", va="center",
               weight="bold", color=COLORS[i], size=10.5)
    for ax, limits in ((a,(3.2,6.1)),(c,(0,8.3))):
        ax.set(yticks=[2,1,0], yticklabels=NAMES, ylim=(-.5,2.5), xlim=limits,
               xlabel="Mean implementation shortfall (bps)")
    heading(b, "Partial fills change the comparison",
            "TWAP minus POV for 10,000 shares. Positive values favor POV.")
    x = [r[0]/100 for r in boundary]
    b.axhline(0, color=GREY, lw=1.2, ls="--")
    for col, text, color, marker in ((3,"All 100 pairs",COLORS[2],"o"),
                                     (2,"Completed pairs only",COLORS[1],"D")):
        b.plot(x, [r[col] for r in boundary], color=color, marker=marker,
               lw=2.2, mec="white", ms=8, label=text)
    b.set(xticks=x, xticklabels=[f"{v:.1f}%" for v in x], ylim=(-.09,.17),
          ylabel="Mean difference (bps)", xlabel="POV target")
    b.legend(frameon=False, loc="upper right", fontsize=10)
    b.annotate("2 completed pairs", (x[0], boundary[0][2]), (15, -1),
               textcoords="offset points", color=GREY, size=10, va="center")
    heading(d, "Cost of unfilled shares  |  60 settings",
            f"A 5 bps residual charge changes the leader in {changed} settings.")
    for y, group in enumerate((counts[3], counts[0])):
        start = 0
        for name, color in zip(NAMES, COLORS):
            n = group[name]
            if n:
                d.barh(y, n, left=start, color=color, height=.49)
                d.text(start+n/2, y, f"{name} {n}" if n > 8 else str(n),
                       ha="center", va="center", weight="bold", color="white")
                start += n
    d.set(xlim=(0,60), yticks=[0,1], yticklabels=["+5 bps","Reported"], ylim=(-.49,1.49),
          xlabel="Settings with lowest mean shortfall")
    fig.text(.055,.067,"Lower shortfall can coincide with lower fill rates. The residual charge applies only to the unfilled fraction and holds fills fixed.",
             color=INK, size=11)
    fig.text(.055,.033,"Settings overlap across studies. Ranking counts use common measurable seeds. Differences in sample means alone do not establish superiority.",
             color=GREY, size=10.5)
    return fig


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--directory", type=Path, default=ROOT/"build-clean-release"/"shortfall-analysis")
    parser.add_argument("--output-directory", type=Path, default=ROOT/"docs"/"figures")
    args = parser.parse_args()
    plt.rcParams.update({"font.size":11, "text.color":INK, "axes.labelcolor":INK,
                         "xtick.color":GREY, "ytick.color":GREY, "svg.hashsalt":"riskbook"})
    fig = overview(args.directory)
    args.output_directory.mkdir(parents=True, exist_ok=True)
    for ext in ("png","svg"):
        path = args.output_directory/f"shortfall_overview.{ext}"
        fig.savefig(path, dpi=180, metadata={"Date":None} if ext=="svg" else {})
        print(path)
    plt.close(fig)


if __name__ == "__main__":
    main()
