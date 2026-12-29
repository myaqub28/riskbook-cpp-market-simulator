#!/usr/bin/env bash
# Run from the repository root. Keep the isolated outputs available for inspection.
set -euo pipefail
exe=${1:?Supply the path to riskbook_equity_export}
work=$(mktemp -d "${TMPDIR:-/tmp}/riskbook-ci-XXXXXXXX")
TMPDIR="$work" bash scripts/reproduce_equity.sh "$exe"
roots=("$work"/riskbook-equity-*)
[[ ${#roots[@]} == 1 && -d "${roots[0]}" ]]
root=${roots[0]}
(
    cd "$root"
    sha256sum --check --quiet SHA256SUMS
    [[ $(wc -l < SHA256SUMS) == 74 ]]
    echo "Verified 74 generated research artifacts"
)

repeat="$work/repeated"
mkdir "$repeat"
export MPLBACKEND=Agg
robust="$root/analysis/robustness.csv"
sides="$root/analysis/equity-side-comparison.csv"
sampling="$root/sampling/sampling.csv"
python scripts/plot_equity_baseline.py "$root/order-size-buy/10000" "$robust" "$repeat"
python scripts/plot_equity_sizes.py "$root/exposure" "$repeat"
python scripts/plot_equity_sensitivity.py "$sampling" "$sides" "$repeat"
python scripts/plot_equity_overview.py "$root/exposure" "$robust" "$sampling" "$sides" "$repeat"
diff -rq "$root/figures" "$repeat"
echo "All 16 equity exports reproduced byte-for-byte"
