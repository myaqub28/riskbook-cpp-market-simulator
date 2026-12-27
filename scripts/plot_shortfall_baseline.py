"""RiskBook baseline and residual cost figures from validated statistical exports."""
import argparse
import csv
import math
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.ticker import PercentFormatter

ROOT = Path(__file__).resolve().parents[1]
NAMES = ("Immediate", "TWAP", "POV")
COLORS = ("#475569", "#0f766e", "#1d4ed8")
MARKERS = ("s", "D", "o")
INK, GREY = "#0f172a", "#475569"


def read(path):
    with path.open(encoding="utf-8", newline="") as f:
        return list(csv.DictReader(f))


def select(rows, study, size, **keys):
    matches = [r for r in rows if r["study"] == study and int(r["parent_quantity"]) == size
               and all(r[k] == v for k, v in keys.items())]
    if len(matches) != 1:
        raise ValueError((study, size, keys))
    return matches[0]


def interval(row):
    m, lo, hi = (float(row["shortfall_bps_"+field]) for field in
                 ("mean", "student_95_lower", "student_95_upper"))
    if not all(map(math.isfinite, (lo, m, hi))) or not lo <= m <= hi:
        raise ValueError("Invalid shortfall interval")
    return m, lo, hi


def frame(title, sub, footer, height, widths):
    fig, axes = plt.subplots(1, 2, figsize=(14, height), width_ratios=widths)
    fig.subplots_adjust(left=.105, right=.96, top=.74, bottom=.21, wspace=.49)
    fig.text(.5, .935, title, ha="center", size=21, weight="bold")
    fig.text(.5, .862, sub, ha="center", color=GREY, size=12)
    fig.text(.5, .039, footer, ha="center", color=GREY, size=10.5)
    for ax in axes:
        ax.set_axisbelow(True)
        ax.grid(axis="x", color="#cbd5e1", linestyle="--", alpha=.72)
        ax.spines[:].set_visible(False)
        ax.tick_params(length=0, pad=8)
    return fig, axes


def baseline(rows, pairs):
    data = [select(rows, "baseline", 10000, strategy=s) for s in NAMES]
    if any(int(r["completed_count"]) != 100 or int(r["observations"]) != 100 or
           abs(float(r["opportunity_contribution_bps_mean"])) > 1e-9 for r in data):
        raise ValueError("Expected fully completed baseline")
    fig, (left, right) = frame("Implementation shortfall for 10,000-share orders",
        "All three strategies completed every order across 100 matched seeds.",
        "Whiskers show 95% Student’s t intervals. A positive difference favors the second strategy.",
        5.6, (1, 1.16))
    left.set_title("Mean shortfall", pad=16)
    right.set_title("Mean paired difference", pad=16)
    right.axvline(0, color=GREY, lw=1.3, zorder=0)
    labels = []
    for i, (a, b) in enumerate(((0, 1), (0, 2), (1, 2))):
        pair = select(pairs, "baseline", 10000, first=NAMES[a], second=NAMES[b])
        labels.append(f"{NAMES[a]} − {NAMES[b]}")
        if int(pair["available"]) != 100 or not math.isclose(
                interval(pair)[0], interval(data[a])[0]-interval(data[b])[0], abs_tol=1e-9):
            raise ValueError("Baseline pair mismatch")
        for ax, row in ((left, data[i]), (right, pair)):
            m, lo, hi = interval(row)
            j = i if ax is left else (b if m > 0 else a)
            ax.errorbar(m, 2-i, xerr=[[m-lo], [hi-m]], color=COLORS[j],
                        fmt=MARKERS[j], ms=9, capsize=5, lw=2, mec="white")
            ax.annotate(f"{m:.2f}" if ax is left else f"{m:+.3f}",
                        (hi, 2-i), (10, 0) if m >= 0 else (-4, 16),
                        ha="left" if m >= 0 else "center", textcoords="offset points",
                        va="center", color=COLORS[j], weight="bold",
                        bbox=dict(facecolor="white", edgecolor="none", pad=1.5))
    for ax, names, limits in ((left, NAMES, (3.25, 6.1)), (right, labels, (-.6, 2.25))):
        ax.set(yticks=[2, 1, 0], yticklabels=names, ylim=(-.48, 2.48),
               xlim=limits, xlabel="Basis points")
    return fig


def components(rows):
    fig, (left, right) = frame("Execution and opportunity costs for larger orders",
        "Each contribution uses the full parent order value at arrival. The black tick marks total shortfall.",
        "100 orders per row. Negative opportunity cost reduces total shortfall. Fill rates include partial executions.",
        7.4, (1.62, 1))
    fig.subplots_adjust(left=.13, wspace=.31, top=.73, bottom=.17)
    left.set_title("Mean contribution to shortfall", pad=31)
    right.set_title("Mean share of order filled", pad=31)
    labels = []
    for i in range(6):
        s = NAMES[i%3]
        q = 25000 if i < 3 else 50000
        r = select(rows, "order_size", q, strategy=s)
        e, o, m, fill = (float(r[k]) for k in ("execution_contribution_bps_mean",
            "opportunity_contribution_bps_mean", "shortfall_bps_mean", "mean_fill_rate"))
        if (int(r["available_shortfall_count"]) != 100 or int(r["observations"]) != 100
                or not math.isclose(e+o, m, abs_tol=1e-9) or not 0 <= fill <= 1):
            raise ValueError((s, q))
        labels.append(f"{q//1000}k   {s}")
        y = 5-i
        left.barh(y, e, height=.36, color="#456b95", label="Execution" if not i else None)
        left.barh(y, o, left=e, height=.36, color="#d97706", label="Opportunity" if not i else None)
        left.plot(m, y, "|", color=INK, ms=23, mew=2)
        if abs(o) >= 0.0005:
            left.text(0.05, y-.33, f"Opportunity {o:+.3f} bps",
                      va="center", fontsize=9, color="#92400e")
        left.text(max(m, e)+.14, y, f"{m:.2f}", va="center", weight="bold")
        right.barh(y, 1, height=.36, color="#edf2f7")
        right.barh(y, fill, height=.36, color=COLORS[i%3])
        right.text(1.04, y, f"{fill:.1%}", va="center", weight="bold")
    for ax in (left, right):
        ax.axhline(2.5, color="#cbd5e1")
        ax.set_ylim(-.5, 5.5)
    left.set(yticks=range(5,-1,-1), yticklabels=labels, xlim=(0,8), xlabel="Basis points")
    left.legend(loc="lower center", bbox_to_anchor=(.5,.995), ncol=2, frameon=False, fontsize=10)
    right.set(yticks=[], xlim=(0,1.3), xticks=[0,.25,.5,.75,1])
    right.xaxis.set_major_formatter(PercentFormatter(1))
    return fig


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--directory", type=Path, default=ROOT/"build-clean-release"/"shortfall-analysis")
    parser.add_argument("--output-directory", type=Path, default=ROOT/"docs"/"figures")
    args = parser.parse_args()
    plt.rcParams.update({"font.size": 11, "text.color": INK, "axes.labelcolor": INK,
                         "axes.titleweight": "bold", "axes.titlesize": 14,
                         "xtick.color": GREY, "ytick.color": GREY, "svg.hashsalt": "riskbook"})
    rows = read(args.directory/"strategy_summary.csv")
    pairs = read(args.directory/"pair_summary.csv")
    args.output_directory.mkdir(parents=True, exist_ok=True)
    for name, fig in (("baseline", baseline(rows, pairs)), ("components", components(rows))):
        for ext in ("png", "svg"):
            path = args.output_directory/f"shortfall_{name}.{ext}"
            fig.savefig(path, dpi=180, metadata={"Date": None} if ext == "svg" else {})
            print(path)
        plt.close(fig)


if __name__ == "__main__":
    main()
