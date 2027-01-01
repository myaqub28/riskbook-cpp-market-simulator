"""Check the risk exporter CLI, deterministic smoke output and CSV structure."""

import csv
import io
import subprocess
import sys
from collections import Counter
from pathlib import Path


def check(text, seeds):
    reader = csv.DictReader(io.StringIO(text))
    header = reader.fieldnames or []
    if len(header) != 50 or len(set(header)) != 50:
        raise ValueError("Expected 50 unique columns")
    settings = set()
    outcomes = Counter()
    strategies = ("Immediate", "TWAP", "POV")
    count = 0
    for row in reader:
        if None in row or None in row.values():
            raise ValueError(f"Wrong field count on line {reader.line_num}")
        key = row["study"], row["setting"]
        if count % (3 * seeds) == 0:
            if key in settings:
                raise ValueError(f"Duplicate setting {key}")
            settings.add(key)
            current = key
        if (key != current or int(row["seed"]) != count // 3 % seeds + 1
                or row["strategy"] != strategies[count % 3]):
            raise ValueError(f"Unexpected ordering on line {reader.line_num}")
        outcome = row["outcome"]
        outcomes[outcome] += 1
        if outcome not in {"parent_rejected", "child_rejected", "completed", "incomplete"}:
            raise ValueError(f"Unknown outcome {outcome}")
        if bool(row["rejection_reason"]) != outcome.endswith("_rejected"):
            raise ValueError("Inconsistent rejection reason")
        if bool(row["rejected_attempt"]) != (outcome == "child_rejected"):
            raise ValueError("Inconsistent child attempt")
        if outcome == "parent_rejected":
            if any(row[field] for field in header[29:]):
                raise ValueError("Unexpected metrics after parent denial")
        else:
            if not row["trade_count"] or not row["cash_cents"]:
                raise ValueError("Missing report or terminal accounting")
        if int(row["executed_quantity"]) + int(row["remaining_quantity"]) != int(row["parent_quantity"]):
            raise ValueError("Quantity mismatch")
        count += 1
    expected = {"child-quantity": 10, "child-notional": 10, "cash": 10,
                "exposure": 10, "combined": 8}
    if Counter(study for study, _ in settings) != expected or count != 144 * seeds:
        raise ValueError("Incomplete design")
    print(f"Verified {count} rows, 50 columns and 48 settings", dict(outcomes))


def main():
    if len(sys.argv) != 3 or sys.argv[1] not in {"--smoke", "--full-csv"}:
        raise SystemExit("Supply --smoke EXECUTABLE or --full-csv CSV")
    path = Path(sys.argv[2]).resolve()
    if sys.argv[1] == "--full-csv":
        check(path.read_text(encoding="utf-8"), 100)
        return
    for args in ([], ["--unknown"], ["--smoke", "extra"]):
        result = subprocess.run([path, *args], capture_output=True)
        if result.returncode != 2 or result.stdout:
            raise ValueError("Invalid command accepted or wrote CSV output")
    first = subprocess.check_output([path, "--smoke"])
    if first != subprocess.check_output([path, "--smoke"]):
        raise ValueError("Smoke exports differ")
    check(first.decode("utf-8"), 1)


if __name__ == "__main__":
    main()
