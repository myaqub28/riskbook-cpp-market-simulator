"""Exercise the equity exporter in a fresh directory without changing research data."""

import csv
import subprocess
import sys
from pathlib import Path
from tempfile import TemporaryDirectory


def require(condition, message):
    if not condition:
        raise ValueError(message)


def rows(file, count, width):
    with file.open(encoding="utf-8", newline="") as stream:
        reader = csv.DictReader(stream)
        require(len(set(reader.fieldnames)) == width, f"Unexpected header in {file}")
        result = list(reader)
    require(len(result) == count, f"Wrong row count in {file}")
    require(all(None not in r and None not in r.values() for r in result), "Ragged CSV")
    return result


def check(directory, side, shares):
    summaries = rows(directory / "risk.csv", 9, 35)
    samples = rows(directory / "equity.csv", 1098, 17)
    for index, summary in enumerate(summaries):
        key = str(index // 3 + 1), ("Immediate", "TWAP", "POV")[index % 3]
        require((summary["seed"], summary["strategy"]) == key, "Unexpected run order")
        require(summary["side"] == side and int(summary["requested"]) == shares, "Wrong order")
        executed = int(summary["executed"])
        require(executed + int(summary["unfilled"]) == shares, "Quantity mismatch")
        require(int(summary["position"]) == (executed if side == "buy" else -executed),
                "Signed position mismatch")
        path = samples[index * 122:(index + 1) * 122]
        for i, sample in enumerate(path):
            require((sample["seed"], sample["strategy"]) == key, "Mixed paths")
            require(int(sample["sample_index"]) == i, "Incorrect sample index")
            require(float(sample["time_seconds"]) == (59 + i if i else 0), "Clock mismatch")
        for column in ("position", "cash_cents", "equity_cents", "total_pnl_cents"):
            require(path[-1][column] == summary[column], f"Terminal mismatch in {column}")
    if shares == 50000:
        require(any(int(r["unfilled"]) > 0 for r in summaries), "Expected partial fills")


def main(executable):
    with TemporaryDirectory() as temp:
        root = Path(temp)
        first, second, sell = (root / name for name in ("first", "second", "sell"))
        for directory in (first, second):
            subprocess.run([executable, directory, "3", "120", "buy", "10000"], check=True)
        subprocess.run([executable, sell, "3", "120", "sell", "50000"], check=True)
        check(first, "buy", 10000)
        check(sell, "sell", 50000)
        for directory, intervals in ((first, "120"), (root / "invalid", "0")):
            run = subprocess.run([executable, directory, "3", intervals, "sell", "50000"],
                                 capture_output=True)
            require(run.returncode == 1, "Invalid request was not rejected cleanly")
        for name in ("risk.csv", "equity.csv"):
            require((first / name).read_bytes() == (second / name).read_bytes(),
                    f"Byte comparison failed for {name}")
    print("Equity export checks passed")


if __name__ == "__main__":
    main(Path(sys.argv[1]).resolve())
