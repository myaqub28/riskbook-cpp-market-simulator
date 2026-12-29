"""Validate single-side equity exports under the fixed baseline market configuration."""

import argparse
import csv
from decimal import Decimal as D, InvalidOperation
from pathlib import Path

BALANCES = """cash_cents position average_entry_cents mark_cents market_value_cents
equity_cents realized_pnl_cents unrealized_pnl_cents total_pnl_cents""".split()
HISTORY = "seed strategy sample_index time_seconds".split() + BALANCES + (
    "peak_seconds peak_cents drawdown_cents drawdown_fraction".split())
RISK = """seed strategy side initial_cash_cents requested executed unfilled fill_rate
execution_cost_bps implementation_shortfall_bps samples measurable missing coverage
terminal_seconds""".split() + BALANCES + """max_drawdown_cents cash_peak_seconds
cash_trough_seconds max_drawdown_fraction relative_peak_seconds relative_trough_seconds
completed_episodes completed_with_gaps longest_completed_seconds open_age_seconds open_has_gaps""".split()
CAPITAL = 200_000_000
STRATEGIES = ("Immediate", "TWAP", "POV")


def require(ok, message):
    if not ok:
        raise ValueError(message)


def read(path, columns):
    with path.open(encoding="utf-8", newline="") as stream:
        reader = csv.reader(stream, strict=True)
        require(next(reader, None) == columns, f"{path}: unexpected header")
        for line, fields in enumerate(reader, 2):
            require(len(fields) == len(columns), f"{path}:{line}: wrong field count")
            row = dict(zip(columns, fields))
            for key, raw in row.items():
                if key in ("strategy", "side"):
                    continue
                try:
                    value = D(raw) if raw else None
                except InvalidOperation as exc:
                    raise ValueError(f"{path}:{line}: invalid {key}") from exc
                require(value is None or (value.is_finite() and abs(value) < D("1e40")),
                        f"{path}:{line}: invalid {key}")
                row[key] = value
            yield row


def check(row, key, expected, tolerance=0):
    actual = row[key]
    if actual is None or expected is None or isinstance(expected, str):
        valid = actual == expected
    else:
        valid = abs(actual - expected) <= tolerance
    require(valid, f"{key}: expected {expected}, got {actual}")


def validate_path(summary, path, side, shares, arrival):
    direction = 1 if side == "buy" else -1
    last_qty, last_cash = 0, CAPITAL
    observed, highs = [], []
    cash_losses, ratios = [], []
    peak = peak_time = None
    for i, row in enumerate(path):
        check(row, "sample_index", i)
        t = row["time_seconds"]
        target = 0 if i == 0 else 60 + D(120) * (i - 1) / (len(path) - 2)
        check(row, "time_seconds", target, D("1e-12"))
        require(not i or t > path[i-1]["time_seconds"], "unordered clock")
        cash, pos, mark = (row[k] for k in ("cash_cents", "position", "mark_cents"))
        require(all(x is not None and x == int(x) for x in (cash, pos)), "invalid balances")
        qty = direction * pos
        paid = direction * (last_cash - cash)
        require(last_qty <= qty <= shares, "inventory direction or quantity")
        require((paid == 0 and qty == last_qty) or paid >= qty - last_qty > 0,
                "cash change inconsistent with trades")
        if i == 0:
            require(qty == 0 and mark is None, "invalid opening")
        if summary["strategy"] == "Immediate" and i > 1:
            require(qty == last_qty, "late Immediate fill")
        if summary["strategy"] == "POV" and i == 1:
            require(qty == 0, "premature POV fill")
        require(mark is None or (mark > 0 and mark * 2 == int(mark * 2)), "invalid midpoint")
        basis = (CAPITAL - cash) / pos if pos else None
        check(row, "average_entry_cents", basis, D("1e-9"))
        check(row, "realized_pnl_cents", 0)
        market = D(0) if not pos else None if mark is None else pos * mark
        equity = None if market is None else cash + market
        pnl = None if equity is None else equity - CAPITAL
        check(row, "market_value_cents", market)
        check(row, "equity_cents", equity)
        check(row, "total_pnl_cents", pnl)
        check(row, "unrealized_pnl_cents", pnl, D("1e-6"))
        last_qty, last_cash = qty, cash
        loss = fraction = None
        if equity is not None:
            observed.append(i)
            if peak is None or equity >= peak:
                highs.append(i)
                peak, peak_time = equity, t
            loss = peak - equity
            fraction = loss / peak  # The flat opening guarantees a positive peak.
            cash_losses.append((loss, peak_time, t))
            ratios.append((fraction, peak_time, t))
        check(row, "peak_cents", peak)
        check(row, "peak_seconds", peak_time)
        check(row, "drawdown_cents", loss)
        check(row, "drawdown_fraction", fraction, D("1e-17"))

    for name in BALANCES:
        check(summary, name, path[-1][name])
    check(summary, "terminal_seconds", 180)
    check(summary, "initial_cash_cents", CAPITAL)
    check(summary, "requested", shares)
    check(summary, "side", side)
    check(summary, "executed", last_qty)
    remaining = shares - last_qty
    check(summary, "unfilled", remaining)
    check(summary, "fill_rate", last_qty / shares, D("1e-15"))
    check(summary, "samples", len(path))
    check(summary, "measurable", len(observed))
    check(summary, "missing", len(path) - len(observed))
    check(summary, "coverage", D(len(observed)) / len(path), D("1e-15"))
    cost = shortfall = None
    if arrival is not None:
        impact = CAPITAL - last_cash - direction * last_qty * arrival
        if last_qty:
            cost = impact * 10000 / (last_qty * arrival)
        if not remaining or mark is not None:
            residual = direction * remaining * (mark - arrival) if remaining else 0
            shortfall = (impact + residual) * 10000 / (shares * arrival)
    check(summary, "execution_cost_bps", cost, D("1e-9"))
    check(summary, "implementation_shortfall_bps", shortfall, D("1e-9"))
    for losses, metric, prefix in ((cash_losses, "max_drawdown_cents", "cash"),
                                   (ratios, "max_drawdown_fraction", "relative")):
        value, start, end = max(losses, key=lambda item: item[0])
        check(summary, metric, value, D("1e-17"))
        check(summary, prefix + "_peak_seconds", start)
        check(summary, prefix + "_trough_seconds", end)

    # A completed episode lies between successive highs with a priced loss between.
    priced = set(observed)
    durations, gaps = [], 0
    for a, b in zip(highs, highs[1:]):
        interior = {i for i in range(a + 1, b) if i in priced}
        if interior:
            durations.append(path[b]["time_seconds"] - path[a]["time_seconds"])
            gaps += len(interior) < b - a - 1
    check(summary, "completed_episodes", len(durations))
    check(summary, "completed_with_gaps", gaps)
    check(summary, "longest_completed_seconds", max(durations, default=None), D("1e-12"))
    age = flag = None
    if observed[-1] > highs[-1]:
        age = path[observed[-1]]["time_seconds"] - path[highs[-1]]["time_seconds"]
        flag = int(any(i not in priced for i in range(highs[-1], len(path))))
    check(summary, "open_age_seconds", age, D("1e-12"))
    check(summary, "open_has_gaps", flag)


def validate(directory, seeds, intervals, side, shares):
    require(seeds > 0 and intervals > 0 and shares > 0, "positive dimensions required")
    risks = read(directory / "risk.csv", RISK)
    samples = read(directory / "equity.csv", HISTORY)
    for seed in range(1, seeds + 1):
        group = {}
        for strategy in STRATEGIES:
            summary = next(risks, None)
            path = [next(samples, None) for _ in range(intervals + 2)]
            for row in [summary, *path]:
                require(row is not None, f"truncated export at {seed}/{strategy}")
                check(row, "seed", seed)
                check(row, "strategy", strategy)
            group[strategy] = summary, path
        # POV submits no order at arrival. Its mark gives the shared pre-trade midpoint.
        arrival = group["POV"][1][1]["mark_cents"]
        for strategy, (summary, path) in group.items():
            try:
                validate_path(summary, path, side, shares, arrival)
            except (ValueError, ArithmeticError, TypeError) as exc:
                raise ValueError(f"seed {seed}, {strategy}: {exc}") from exc
    require(next(risks, None) is None and next(samples, None) is None, "extra records")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    parser.add_argument("--seeds", type=int, default=100)
    parser.add_argument("--intervals", type=int, default=120)
    parser.add_argument("--side", choices=("buy", "sell"), default="buy")
    parser.add_argument("--shares", type=int, default=10000)
    args = parser.parse_args()
    validate(**vars(args))
    print(f"Validated {3 * args.seeds:,} summaries and {3 * args.seeds * (args.intervals+2):,} samples")
