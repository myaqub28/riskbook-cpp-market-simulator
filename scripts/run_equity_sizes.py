"""Generate validated, matched order-size studies in a new directory."""

import argparse
import csv
import hashlib
import io
import subprocess
from pathlib import Path

import analyze_equity

SIZES = (100, 250, 500, 1000, 2500, 5000, 10000, 25000, 50000)
STRATEGIES = ("Immediate", "TWAP", "POV")
METRICS = ("max_drawdown_usd", "fill_pct", "completion_pct", "coverage_pct", "terminal_pnl_usd")


def require(condition, message):
    if not condition:
        raise ValueError(message)


def collect(rows, side, shares, seeds):
    require(len(rows) == 60, "Expected 60 estimates per size")
    single = {}
    for row in rows:
        require((row["side"], int(row["shares"]), int(row["seeds"]), int(row["intervals"]))
                == (side, shares, seeds, 120), "Unexpected study configuration")
        key = row["metric"], row["first"], row["second"]
        require(key not in single, f"Repeated estimate {key}")
        single[key] = row
    for strategy in STRATEGIES:
        result = {"side": side, "shares": shares, "strategy": strategy}
        for metric in METRICS:
            row = single[metric, strategy, ""]
            if metric != "terminal_pnl_usd":
                require(int(row["n"]) == seeds, f"Incomplete {metric}")
            result[metric] = row["mean"]
        result["terminal_pnl_n"] = single["terminal_pnl_usd", strategy, ""]["n"]
        yield result


def run(executable, output, side, seeds):
    require(executable.is_file(), "Missing equity export executable")
    require(seeds > 0, "Seed count must be positive")
    output.mkdir(exist_ok=False)
    estimates, overview = [], []
    for shares in SIZES:
        folder = output / str(shares)
        subprocess.run([executable, folder, str(seeds), "120", side, str(shares)], check=True)
        buffer = io.StringIO()
        analyze_equity.analyze(folder, seeds, 120, side, shares, buffer)
        rows = list(csv.DictReader(io.StringIO(buffer.getvalue())))
        overview.extend(collect(rows, side, shares, seeds))
        estimates.extend(rows)
        print(f"Validated {side} {shares:,} shares", flush=True)
    for name, data in (("estimates.csv", estimates), ("overview.csv", overview)):
        with (output / name).open("x", newline="", encoding="utf-8") as stream:
            writer = csv.DictWriter(stream, fieldnames=list(data[0]), lineterminator="\n")
            writer.writeheader()
            writer.writerows(data)
    with (output / "SHA256SUMS").open("x", encoding="ascii") as manifest:
        for path in sorted(output.rglob("*.csv")):
            digest = hashlib.sha256(path.read_bytes()).hexdigest()
            print(digest, path.relative_to(output).as_posix(), sep="  ", file=manifest)
    print(f"{len(estimates)} estimates, {len(overview)} overview rows")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("executable", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--side", choices=("buy", "sell"), default="buy")
    parser.add_argument("--seeds", type=int, default=100)
    args = parser.parse_args()
    run(args.executable.resolve(), args.output, args.side, args.seeds)
