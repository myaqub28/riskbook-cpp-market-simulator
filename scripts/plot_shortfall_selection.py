"""TWAP minus POV selection shifts near the completion boundary."""
import argparse
import math
from pathlib import Path

from plot_shortfall_baseline import COLORS, GREY, INK, ROOT, plt, read

TEAL, BLUE = COLORS[1:]


def boundary(rows):
    data = {}
    for r in rows:
        if (r["study"], r["first"], r["second"]) != ("boundary", "TWAP", "POV"):
            continue
        key = int(r["participation_bps"])
        if key in data or (int(r["parent_quantity"]), float(r["execution_seconds"]),
                           float(r["arrival_rate"])) != (10000, 120, 100):
            raise ValueError("Unexpected boundary configuration")
        data[key] = r
    if set(data) != set(range(600, 751, 10)):
        raise ValueError("Incomplete boundary grid")
    return data


def prepare(directory):
    data = boundary(read(directory / "selection_summary.csv"))
    pairs = boundary(read(directory / "pair_summary.csv"))
    result = []
    for key, row in sorted(data.items()):
        if row["status"] != "mixed":
            continue
        pair = pairs[key]
        n = int(row["completed_available"])
        a, c, i, shift, low, high = (float(row[k]) for k in (
            "available_shortfall_bps", "completed_shortfall_bps", "incomplete_shortfall_bps",
            "shift_shortfall_bps", "shift_p025_bps", "shift_p975_bps"))
        used = int(row["bootstrap_valid"])
        if not (0 < n < 100 and int(row["available"]) == int(pair["available"]) == 100
                and n == int(pair["completed_bps_count"]) and low <= high
                and used + int(row["bootstrap_no_completed"]) == 10000
                and all(math.isfinite(v) for v in (a, c, i, shift, low, high))
                and int(row["ranking_reversal"]) == int(a*c < 0)):
            raise ValueError(f"Invalid counts or estimates at {key}")
        for x, y in ((a, float(pair["shortfall_bps_mean"])),
                     (c, float(pair["completed_bps_mean"])),
                     (shift, a-c), (shift, (100-n)/100*(i-c))):
            if not math.isclose(x, y, abs_tol=1e-9):
                raise ValueError(f"Inconsistent selection shift at {key}")
        result.append((key, n, c, a, shift, low, high, used))
    if ([r[0] for r in result] != list(range(610, 671, 10)) or
            [r[0] for r in result if r[2]*r[3] < 0] != list(range(610, 651, 10)) or
            result[0][1] != 2 or any(r[7] != 10000 for r in result[1:])):
        raise ValueError("Revisit annotations for changed data")
    return result


def plot(rows):
    fig = plt.figure(figsize=(14, 7.5))
    fig.text(.5, .93, "How partial fills change the TWAP–POV comparison",
             ha="center", weight="bold", size=21)
    fig.text(.5, .86, "From 6.1% through 6.5%, the mean shortfall difference changes sign when all 100 matched pairs are included.",
             ha="center", color=GREY, size=12)
    table, ax = fig.subplots(1, 2, gridspec_kw={"width_ratios": [1.22, 1]})
    fig.subplots_adjust(left=.035, right=.965, top=.72, bottom=.26, wspace=.07)
    table.set_xlim(0, 1)
    table.axis("off")
    for panel in (table, ax):
        panel.set_ylim(-.5, 6.5)
        for y in (0, 2, 4, 6):
            panel.axhspan(y-.49, y+.49, color="#f1f5f9", zorder=-3)
    columns = (.09, .315, .585, .85)
    for x, label in zip(columns, ("POV\ntarget", "Jointly\ncompleted", "Completed\npairs only", "All\npairs")):
        table.text(x, 6.75, label, ha="center", va="bottom", weight="bold", fontsize=11)
    ax.set_title("Change in mean difference (bps)", weight="bold", size=13, pad=17)
    ax.set_xlim(-.012, .33)
    ax.set_yticks([])
    ax.spines[:].set_visible(False)
    ax.tick_params(length=0, pad=8)
    ax.grid(axis="x", color="#cbd5e1", ls="--", zorder=-1)
    ax.axvline(0, color=GREY, lw=1.1)
    for index, (target, n, c, a, shift, lo, hi, used) in enumerate(rows):
        y = 6-index
        for x, text, color in zip(columns, (f"{target/100:.1f}%", f"{n} / 100", f"{c:+.4f}", f"{a:+.4f}"),
                                  (INK, GREY, TEAL if c < 0 else BLUE, TEAL if a < 0 else BLUE)):
            table.text(x, y, text, color=color, ha="center", va="center", weight="bold")
        ax.hlines(y, lo, hi, color=GREY, lw=2)
        ax.vlines([lo, hi], y-.1, y+.1, color=GREY, lw=1.5)
        ax.plot(shift, y, "o", color=INK, ms=7, mec="white")
        ax.annotate(f"{shift:+.3f}", (hi, y), (7, 0), textcoords="offset points",
                    va="center", size=10, weight="bold")
    fig.text(.5, .155, "TWAP minus POV (bps)    •    Negative favors TWAP    •    Positive favors POV    •    Change = all pairs minus completed pairs only",
             color=GREY, ha="center", size=11)
    fig.text(.5, .092, "Whiskers show pointwise 95% bootstrap intervals for the change. A sign change alone does not establish a strategy advantage.",
             ha="center", size=10.5)
    fig.text(.5, .045, f"At 6.1%, only two pairs completed. The interval uses the {rows[0][7]:,} of 10,000 resamples with at least one completed pair.",
             ha="center", size=10.5, color=GREY)
    return fig


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--directory", type=Path, default=ROOT/"build-clean-release"/"shortfall-analysis")
    parser.add_argument("--output-directory", type=Path, default=ROOT/"docs"/"figures")
    args = parser.parse_args()
    plt.rcParams.update({"font.size": 11, "text.color": INK, "xtick.color": GREY,
                         "svg.hashsalt": "riskbook"})
    fig = plot(prepare(args.directory))
    args.output_directory.mkdir(parents=True, exist_ok=True)
    for ext in ("png", "svg"):
        path = args.output_directory / f"shortfall_selection.{ext}"
        fig.savefig(path, dpi=180, metadata={"Date": None} if ext == "svg" else {})
        print(path)
    plt.close(fig)


if __name__ == "__main__":
    main()
