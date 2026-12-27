"""Benchmark rankings and a fixed-fill residual penalty illustration."""
import argparse
import math
from collections import Counter, defaultdict
from pathlib import Path

from plot_shortfall_baseline import COLORS, GREY, INK, NAMES, ROOT, plt, read

SCENARIOS = ("reported", "shared_median", "zero_drift", "residual_plus_5bp")
LABELS = ("Reported", "Shared median", "Zero drift", "+5 bps on residual")


def prepare(rows):
    groups = defaultdict(dict)
    for r in rows:
        key = (r["study"], int(r["parent_quantity"]), float(r["execution_seconds"]),
               float(r["arrival_rate"]), int(r["participation_bps"]))
        s = r["strategy"]
        if s in groups[key]:
            raise ValueError("Duplicate benchmark row")
        groups[key][s] = r
    if len(groups) != 60:
        raise ValueError("Expected 60 study settings")
    counts = [Counter() for _ in SCENARIOS]
    changed = 0
    for group in groups.values():
        if set(group) != set(NAMES) or len({int(r["common_count"]) for r in group.values()}) != 1:
            raise ValueError("Unmatched strategies")
        for r in group.values():
            fill = float(r["common_fill"])
            stressed = float(r["reported_bps"]) + 5*(1-fill)
            if not (0 <= fill <= 1 and 0 < int(r["common_count"]) <= 100 and
                    math.isclose(stressed, float(r["residual_plus_5bp_bps"]), abs_tol=1e-9)):
                raise ValueError("Invalid residual adjustment")
        winners = []
        for scenario, count in zip(SCENARIOS, counts):
            means = {s: float(group[s][scenario+"_bps"]) for s in NAMES}
            if not all(map(math.isfinite, means.values())):
                raise ValueError("Nonfinite cost")
            ranks = {s: 1+sum(x < means[s]-1e-10 for x in means.values()) for s in NAMES}
            if list(ranks.values()).count(1) != 1 or any(
                    ranks[s] != int(group[s][scenario+"_rank"]) for s in NAMES):
                raise ValueError("Tied winner or inconsistent ranking")
            winners.append(min(means, key=means.get))
            count[winners[-1]] += 1
        changed += winners[0] != winners[-1]
    example = groups[("order_size", 50000, 120, 100, 1000)]
    if set(example) != set(NAMES):
        raise ValueError("Missing 50,000-share example")
    return counts, changed, example


def plot(counts, changed, example):
    fig, (left, right) = plt.subplots(1, 2, figsize=(14, 7.2))
    fig.subplots_adjust(left=.156, right=.901, wspace=.30, top=.73, bottom=.285)
    fig.text(.5, .925, "How residual costs affect execution strategy rankings",
             ha="center", weight="bold", size=21)
    fig.text(.5, .848, f"Adding 5 bps to the unfilled portion changes which strategy has the lowest mean shortfall in {changed} of 60 settings.",
             ha="center", color=GREY, size=12)
    for ax in (left, right):
        ax.spines[:].set_visible(False)
        ax.tick_params(length=0, pad=8)
        ax.set_axisbelow(True)
    left.set_title("Settings with the lowest mean shortfall", size=13, weight="bold", pad=17)
    for y, count in enumerate(reversed(counts)):
        start = 0
        for s, color in zip(NAMES, COLORS):
            n = count[s]
            if n:
                left.barh(y, n, left=start, height=.53, color=color)
                left.text(start+n/2, y, str(n), ha="center", va="center", color="white", weight="bold")
            start += n
    left.set(yticks=range(4), yticklabels=LABELS[::-1], xlim=(0,60), ylim=(-.5,3.5),
             xlabel="Study settings", xticks=range(0,61,10))
    left.grid(axis="x", color="#dbe3ed", ls="--")
    right.set_title("50,000-share orders at fixed fill rates", size=13, weight="bold", pad=17)
    right.set(xlim=(0,5), ylim=(2,7), ylabel="Mean shortfall (bps)",
              xlabel="Additional cost on unfilled shares (bps)")
    right.grid(axis="y", color="#dbe3ed", ls="--")
    for s, color, marker in zip(NAMES, COLORS, ("s","D","o")):
        row = example[s]
        lo, hi = (float(row[k+"_bps"]) for k in ("reported", "residual_plus_5bp"))
        right.plot([0,5], [lo,hi], marker=marker, color=color, lw=2.6, ms=7,
                   clip_on=False, label=s)
        right.annotate(f"{hi:.2f}", (5,hi), (10,0), textcoords="offset points",
                       va="center", color=color, weight="bold")
    twap, pov = example["TWAP"], example["POV"]
    cross = ((float(twap["reported_bps"])-float(pov["reported_bps"])) /
             (float(twap["common_fill"])-float(pov["common_fill"])))
    height = float(pov["reported_bps"])+cross*(1-float(pov["common_fill"]))
    right.vlines(cross, 2, height, color=GREY, ls="--", lw=1.3)
    right.annotate(f"TWAP and POV equal\nat {cross:.2f} bps", (cross,height),
                   xytext=(3.0,3.04), ha="center", fontsize=10, color=GREY,
                   arrowprops=dict(arrowstyle="->", color=GREY))
    fig.legend(*right.get_legend_handles_labels(), loc="center", bbox_to_anchor=(.5,.167),
               frameon=False, ncol=3)
    fig.text(.5,.092,"Shared median uses the three strategies’ median terminal midpoint per seed. Zero drift values unfilled shares at arrival.",
             ha="center", size=10.5, color=GREY)
    fig.text(.5,.043,"The penalty is hypothetical. Each setting uses common measurable seeds. Settings can overlap across studies.",
             ha="center", size=10.5, color=GREY)
    return fig


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--directory", type=Path, default=ROOT/"build-clean-release"/"shortfall-analysis")
    parser.add_argument("--output-directory", type=Path, default=ROOT/"docs"/"figures")
    args = parser.parse_args()
    plt.rcParams.update({"font.size":11, "text.color":INK, "axes.labelcolor":INK,
                         "xtick.color":GREY, "ytick.color":GREY, "svg.hashsalt":"riskbook"})
    fig = plot(*prepare(read(args.directory/"benchmark_summary.csv")))
    args.output_directory.mkdir(parents=True, exist_ok=True)
    for ext in ("png", "svg"):
        path = args.output_directory/f"shortfall_benchmarks.{ext}"
        fig.savefig(path, dpi=180, metadata={"Date":None} if ext=="svg" else {})
        print(path)
    plt.close(fig)


if __name__ == "__main__":
    main()
