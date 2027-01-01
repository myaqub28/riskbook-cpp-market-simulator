#!/usr/bin/env bash
set -euo pipefail

exporter=${1:?Supply the risk export executable}
test -x "$exporter"
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
export MPLBACKEND=Agg
export OPENBLAS_NUM_THREADS=1

python scripts/check_risk_export.py --smoke "$exporter"

for run in first second; do
    out="$work/$run"
    mkdir "$out"

    "$exporter" --all > "$out/observations.csv"

    python scripts/check_risk_export.py \
        --full-csv "$out/observations.csv"

    python scripts/validate_risk.py \
        "$out/observations.csv"

    python scripts/analyze_risk.py \
        "$out/observations.csv" \
        "$out/analysis.csv" \
        --seed 53616 \
        --draws 5000

    python scripts/plot_risk.py \
        "$out/analysis.csv" \
        "$out/figures"
done

cd "$work"

cmp first/observations.csv second/observations.csv
cmp first/analysis.csv second/analysis.csv
diff -qr first/figures second/figures

python - <<'PY'
import csv
import math
from pathlib import Path

from PIL import Image

with open("first/analysis.csv", newline="", encoding="utf-8") as stream:
    rows = list(csv.DictReader(stream))

keys = {
    tuple(r[k] for k in ("study", "setting", "metric", "first", "second"))
    for r in rows
}

if (
    len(rows) != 3168
    or len(keys) != 3168
    or sum(bool(r["second"]) for r in rows) != 1584
):
    raise ValueError("Unexpected risk analysis coverage")

for r in rows:
    n = int(r["n"])

    if not 0 <= n <= 100 or bool(r["mean"]) != (n > 0):
        raise ValueError(r)

    if n and not math.isfinite(float(r["mean"])):
        raise ValueError(r)

    for method in ("t", "bootstrap"):
        lo, hi = (
            r[f"{method}_ci95_{side}"]
            for side in ("low", "high")
        )

        if r["second"] and n >= 2:
            if not -math.inf < float(lo) <= float(hi) < math.inf:
                raise ValueError(r)
        elif lo or hi:
            raise ValueError(r)

names = (
    "cash",
    "child-notional",
    "child-quantity",
    "combined",
    "exposure",
    "paired",
)

files = {
    Path("first/figures") / f"risk-{name}.png"
    for name in names
}

if set(Path("first/figures").iterdir()) != files:
    raise ValueError("Unexpected figure set")

for path in sorted(files):
    size = (1980, 864) if path.stem == "risk-paired" else (2520, 1260)

    with Image.open(path) as image:
        if image.format != "PNG" or image.size != size:
            raise ValueError(path)

        image.verify()
PY

sha256sum first/*.csv first/figures/*.png

echo "PASS: Risk exports, statistical summaries and six figures reproduced"
