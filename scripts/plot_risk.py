"""Plot the validated pre-trade risk study and paired baseline costs."""

import argparse
import csv
from itertools import combinations
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np
from matplotlib.colors import LinearSegmentedColormap

from validate_risk import STRATEGIES, design

INK, TEAL, BLUE = "#475569", "#0f766e", "#1d4ed8"
TITLES = {
    "child-quantity": "Child order size limits",
    "child-notional": "Child order notional limits",
    "cash": "Available cash",
    "exposure": "Position and gross exposure limits",
    "combined": "Combined risk controls",
}
METRICS = ("fill_pct", "completion_pct", "parent_rejection_pct", "child_rejection_pct")


def label(key):
    if key == "unrestricted":
        return "Unrestricted"
    if key.startswith("q"):
        return " + ".join(name for name, bit in zip(("Size", "Cash", "Gross"), key[1::3])
                          if bit == "1") or "None enabled"
    prefix, number = key.rsplit("-", 1)
    unit = {"shares": "", "long": "Long ", "usd": "$", "gross-usd": "Gross $"}[prefix]
    return unit + f"{int(number):,}" + (" shares" if prefix in ("shares", "long") else "")


def read(path):
    data = {}
    with path.open(newline="", encoding="utf-8") as stream:
        for r in csv.DictReader(stream):
            key = tuple(r[k] for k in ("study", "setting", "metric", "first", "second"))
            if key in data:
                raise ValueError(key)
            data[key] = r
    if len(data) != 3168:
        raise ValueError("Expected 3,168 summaries")
    return data


def rates(data, study):
    settings = [k for s, k, _ in design() if s == study]
    fig, axes = plt.subplots(1, 4, figsize=(14, 7))
    fig.subplots_adjust(left=.16, right=.98, top=.79, bottom=.11, wspace=.15)
    fig.suptitle(TITLES[study], fontsize=19, weight="bold", y=.96)
    fig.text(.5, .88, "100 simulated seeds per strategy   •   All values in percent",
             ha="center", color=INK)
    names = ("Mean fill", "Completed", "Parent rejected", "Child rejected")
    for i, (ax, metric, title) in enumerate(zip(axes, METRICS, names)):
        rows = [data[study, k, metric, s, ""] for k in settings for s in STRATEGIES]
        values = np.array([float(r["mean"]) for r in rows]).reshape(-1, 3)
        if any(r["n"] != "100" for r in rows) or not ((values >= 0) & (values <= 100)).all():
            raise ValueError((study, metric))
        color = TEAL if i < 2 else BLUE
        cmap = LinearSegmentedColormap.from_list("rate", ["#f1f5f9", color])
        ax.imshow(values, cmap=cmap, vmin=0, vmax=100, aspect="auto", interpolation="nearest")
        ax.set_title(title, pad=12, color=color, weight="bold")
        ax.set_xticks(range(3), STRATEGIES, fontsize=9)
        ax.xaxis.tick_top()
        ax.set_yticks(range(len(settings)), [label(k) for k in settings] if not i else [])
        ax.tick_params(length=0, pad=6)
        for spine in ax.spines.values():
            spine.set_visible(False)
        for (y, x), v in np.ndenumerate(values):
            text = f"{v:.2f}".rstrip("0").rstrip(".")
            ax.text(x, y, text, ha="center", va="center", color="white" if v >= 65 else "#0f172a")
    note = "Mean fill measures shares executed. Completion requires the full 10,000 shares."
    if study == "combined":
        note = "Size cap 1,350 shares   •   Cash check USD 750,000   •   Gross cap USD 1,000,000"
    fig.text(.5, .045, note, ha="center", color=INK)
    return fig


def paired(data):
    fig, ax = plt.subplots(figsize=(11, 4.8))
    fig.subplots_adjust(left=.21, right=.97, top=.74, bottom=.21)
    fig.suptitle("Implementation shortfall without risk limits", weight="bold", fontsize=17)
    pairs = list(combinations(STRATEGIES, 2))
    for y, (a, b) in enumerate(pairs):
        r = data["child-quantity", "unrestricted", "shortfall_bps", a, b]
        mean = float(r["mean"])
        for offset, method, name, color in [
                (-.1, "t", "Student t", TEAL), (.1, "bootstrap", "Bootstrap", BLUE)]:
            lo, hi = [float(r[f"{method}_ci95_{end}"]) for end in ("low", "high")]
            if r["n"] != "100" or not np.isfinite([lo, mean, hi]).all() or lo > hi:
                raise ValueError((a, b))
            ax.hlines(y + offset, lo, hi, color=color, lw=3, label=name if not y else None)
            ax.plot(mean, y + offset, "o", color=color)
        ax.text(mean, y - .25, f"{mean:+.3f}", ha="center", color=INK)
    ax.set_yticks(range(3), [f"{a} − {b}" for a, b in pairs])
    ax.set_ylim(2.45, -.6)
    ax.axvline(0, color=INK, ls="--")
    ax.grid(axis="x", color="#dbe3ed")
    ax.set_xlabel("Mean difference (bps)   •   Positive means higher cost for the first strategy")
    ax.legend(loc="lower center", bbox_to_anchor=(.5, 1), ncol=2, frameon=False)
    fig.text(.5, .04, "Pointwise 95% intervals   •   100 matched seeds   •   5,000 bootstrap draws",
             ha="center", color=INK)
    return fig


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("analysis", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    data = read(args.analysis)
    args.output.mkdir(parents=True, exist_ok=True)
    for study in (*TITLES, "paired"):
        fig = paired(data) if study == "paired" else rates(data, study)
        path = args.output / f"risk-{study}.png"
        fig.savefig(path, dpi=180)
        plt.close(fig)
        print(path)


if __name__ == "__main__":
    main()
