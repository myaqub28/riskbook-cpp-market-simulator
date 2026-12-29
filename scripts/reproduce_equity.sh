#!/usr/bin/env bash
# Run from the repository root with the research Python environment active.
set -euo pipefail
exe=${1:?Supply the path to riskbook_equity_export}
[[ -x "$exe" && -f "$exe" ]] || { echo "Invalid exporter: $exe" >&2; exit 1; }
root=$(mktemp -d "${TMPDIR:-/tmp}/riskbook-equity-XXXXXXXX")
echo "Research directory: $root"
export MPLBACKEND=Agg
buy="$root/order-size-buy"
sell="$root/order-size-sell"
plots="$root/figures"
mkdir "$plots" "$root/analysis"
sides="$root/analysis/equity-side-comparison.csv"
robust="$root/analysis/robustness.csv"
sampling="$root/sampling/sampling.csv"

for side in buy sell; do
    folder="$root/order-size-$side"
    python scripts/run_equity_sizes.py "$exe" "$folder" --side "$side"
    (cd "$folder" && sha256sum --check SHA256SUMS)
done
python scripts/study_equity_sampling.py "$exe" "$root/sampling"
python scripts/compare_equity_sides.py "$buy" "$sell" "$sides"
python scripts/analyze_equity_exposure.py "$buy" "$sell" "$root/exposure"
python scripts/robust_equity.py "$root/exposure" "$robust"
python scripts/plot_equity_baseline.py "$buy/10000" "$robust" "$plots"
python scripts/plot_equity_sizes.py "$root/exposure" "$plots"
python scripts/plot_equity_sensitivity.py "$sampling" "$sides" "$plots"
python scripts/plot_equity_overview.py "$root/exposure" "$robust" "$sampling" "$sides" "$plots"

python - "$root" <<'PY'
import csv
from pathlib import Path
import sys
from xml.etree import ElementTree

root = Path(sys.argv[1])
for path, count in {
    "exposure/paths.csv": 5400,
    "exposure/exposure.csv": 54,
    "exposure/paired.csv": 108,
    "analysis/robustness.csv": 162,
    "sampling/sampling.csv": 18,
    "analysis/equity-side-comparison.csv": 270,
}.items():
    with (root / path).open(encoding="utf-8", newline="") as stream:
        actual = sum(1 for _ in csv.DictReader(stream))
    if actual != count:
        raise ValueError(f"{path}: expected {count}, got {actual}")
    print(f"{path}: {actual} rows")

for stem in ("baseline_paths", "baseline_drawdown", "sizes_exposure", "sizes_drawdown",
             "sampling", "sides", "overview", "robustness"):
    base = root / "figures" / f"equity_{stem}"
    if base.with_suffix(".png").read_bytes()[:8] != b"\x89PNG\r\n\x1a\n":
        raise ValueError(f"Invalid PNG header: {base}")
    if ElementTree.parse(base.with_suffix(".svg")).getroot().tag != "{http://www.w3.org/2000/svg}svg":
        raise ValueError(f"Invalid SVG root: {base}")
print("Verified 8 PNG headers and 8 SVG documents")
PY
(cd "$root" && find . -type f \( -name '*.csv' -o -name '*.png' -o -name '*.svg' \) -print0 |
    LC_ALL=C sort -z | xargs -0 sha256sum > SHA256SUMS)
echo "Reproduction complete: $root"
