import argparse
import csv
import statistics
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

EXECUTABLE = ROOT / "build-release" / "riskbook"

RESULTS_DIRECTORY = ROOT / "benchmarks" / "results"

EVENT_COUNTS = [
    10_000,
    50_000,
    100_000,
    250_000,
    500_000,
    1_000_000,
]

REPETITIONS = 5

SEED = 42

def run_simulation(events: int) -> dict:
    process = subprocess.run(
        [str(EXECUTABLE), str(events), str(SEED)],
        capture_output=True,
        text=True,
        check=True,
    )

    metrics = {}

    for line in process.stdout.splitlines():
        if ":" in line:
            key, value = line.split(":", 1)
            metrics[key.strip()] = value.strip()

    if metrics.get("Accounting checks") != "PASSED":
        raise RuntimeError("Simulation accounting checks failed")

    if int(metrics["Events processed"]) != events:
        raise RuntimeError("Unexpected processed event count")

    return {
        "events": events,
        "seed": SEED,
        "runtime_seconds": float(metrics["Runtime (s)"]),
        "events_per_second": float(metrics["Events per second"]),
        "active_orders": int(metrics["Active orders"]),
        "trades": int(metrics["Executed trades"]),
        "traded_volume": int(metrics["Traded volume"]),
        "limit_orders": int(metrics["Limit orders"]),
        "market_orders": int(metrics["Market orders"]),
        "cancellations": int(metrics["Successful cancellations"]),
    }

def write_csv(path: Path, rows: list[dict]) -> None:
    if not rows:
        raise ValueError("No benchmark data to write")

    with path.open("w", newline="", encoding="utf-8") as file:
        writer = csv.DictWriter(
            file,
            fieldnames=list(rows[0].keys()),
            lineterminator="\n",
        )

        writer.writeheader()
        writer.writerows(rows)

def summarize_results(
    events: int,
    runs: list[dict],
) -> dict:
    runtimes = [
        run["runtime_seconds"]
        for run in runs
    ]

    throughputs = [
        run["events_per_second"]
        for run in runs
    ]

    return {
        "events": events,
        "repetitions": len(runs),
        "seed": SEED,
        "min_seconds": min(runtimes),
        "max_seconds": max(runtimes),
        "mean_seconds": statistics.mean(runtimes),
        "median_seconds": statistics.median(runtimes),
        "stddev_seconds": statistics.stdev(runtimes),
        "median_events_per_second": statistics.median(
            throughputs
        ),
        "active_orders": runs[0]["active_orders"],
        "trades": runs[0]["trades"],
        "traded_volume": runs[0]["traded_volume"],
    }

def verify_consistency(runs: list[dict]) -> None:
    fields = [
        "events",
        "seed",
        "active_orders",
        "trades",
        "traded_volume",
        "limit_orders",
        "market_orders",
        "cancellations",
    ]

    reference = runs[0]

    for run in runs[1:]:
        for field in fields:
            if run[field] != reference[field]:
                raise RuntimeError(
                    f"Inconsistent simulation result for {field}"
                )

def main() -> None:
    parser = argparse.ArgumentParser(
        description="Run RiskBook performance experiments"
    )

    parser.add_argument(
        "--label",
        required=True,
        choices=["baseline", "optimized"],
        help="Implementation being measured",
    )

    args = parser.parse_args()

    if not EXECUTABLE.is_file():
        raise FileNotFoundError(
            f"RiskBook executable missing: {EXECUTABLE}"
        )

    RESULTS_DIRECTORY.mkdir(
        parents=True,
        exist_ok=True,
    )

    raw_path = RESULTS_DIRECTORY / f"{args.label}_raw.csv"

    summary_path = (
        RESULTS_DIRECTORY / f"{args.label}_summary.csv"
    )

    if raw_path.exists() or summary_path.exists():
        raise FileExistsError(
            "Benchmark results already exist. "
            "Preserve or rename them before repeating."
        )

    all_runs = []
    summaries = []

    print("RiskBook Performance Benchmark")
    print(f"Implementation: {args.label}")
    print(f"Repetitions: {REPETITIONS}")
    print(f"Random seed: {SEED}")

    print("\nRunning warm-up simulation...", flush=True)

    run_simulation(10_000)

    for events in EVENT_COUNTS:
        print(
            f"\nBenchmarking {events:,} events",
            flush=True,
        )

        runs = []

        for repetition in range(1, REPETITIONS + 1):
            result = run_simulation(events)

            result["repetition"] = repetition

            runs.append(result)
            all_runs.append(result)

            print(
                f"  Run {repetition}/{REPETITIONS}: "
                f"{result['runtime_seconds']:.6f} s | "
                f"{result['events_per_second']:,.2f} events/s",
                flush=True,
            )

        verify_consistency(runs)

        summary = summarize_results(events, runs)

        summaries.append(summary)

        print(
            f"  Median runtime: "
            f"{summary['median_seconds']:.6f} s",
            flush=True,
        )

        print(
            f"  Median throughput: "
            f"{summary['median_events_per_second']:,.2f} events/s",
            flush=True,
        )

        write_csv(raw_path, all_runs)
        write_csv(summary_path, summaries)

    print("\nBenchmark completed successfully.")

    print(f"Raw measurements: {raw_path}")
    print(f"Summary statistics: {summary_path}")


if __name__ == "__main__":
    main()
