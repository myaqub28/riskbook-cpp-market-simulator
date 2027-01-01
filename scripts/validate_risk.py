"""Independent checks for the 48-setting buy-side risk study, seeds 1-100."""

import argparse
import csv
import itertools
import math
from collections import Counter

FIELDS = (
    'study setting seed strategy side parent_quantity reference_price_cents '
    'arrival_rate warmup_seconds execution_seconds twap_slices participation_bps '
    'pov_observations opening_cash_cents max_child_quantity '
    'max_child_notional_cents enforce_cash max_long_position '
    'max_gross_exposure_cents outcome submitted_children executed_quantity '
    'remaining_quantity fill_rate executed_notional_cents rejection_reason '
    'rejected_attempt rejection_measured rejection_allowed trade_count '
    'external_volume participation_rate average_execution_price_usd '
    'arrival_midpoint_usd terminal_midpoint_usd execution_cost_usd '
    'execution_cost_bps opportunity_cost_usd opportunity_cost_bps shortfall_usd '
    'shortfall_bps cash_cents position average_entry_cents mark_cents '
    'market_value_cents equity_cents realized_pnl_cents unrealized_pnl_cents '
    'total_pnl_cents '
).split()
STRATEGIES = ("Immediate", "TWAP", "POV")


def design():
    # Opening cents, child shares, child cents, cash flag, long shares, gross cents.
    base = (200000000, None, None, 0, None, None)
    yield "child-quantity", "unrestricted", base
    for q in (0, 833, 834, 1000, 1250, 1350, 1500, 9999, 10000):
        yield "child-quantity", f"shares-{q}", (base[0], q, None, 0, None, None)
    yield "child-notional", "unrestricted", base
    for d in (0, 83300, 83400, 83500, 125000, 135000, 150000, 1000000, 1001000):
        yield "child-notional", f"usd-{d}", (base[0], None, d*100, 0, None, None)
    yield "cash", "unrestricted", base
    for d in (0, 250000, 500000, 750000, 999000, 1000000, 1000500, 1001000, 2000000):
        yield "cash", f"usd-{d}", (d*100, None, None, 1, None, None)
    yield "exposure", "unrestricted", base
    for q in (7500, 9999, 10000, 10001):
        yield "exposure", f"long-{q}", (base[0], None, None, 0, q, None)
    for d in (999000, 999900, 1000000, 1000100, 1001000):
        yield "exposure", f"gross-usd-{d}", (base[0], None, None, 0, None, d*100)
    for q, c, g in itertools.product(range(2), repeat=3):
        yield "combined", f"q{q}-c{c}-g{g}", (
            75000000, 1350 if q else None, None, c, None, 100000000 if g else None)


def require(condition, message):
    if not condition:
        raise ValueError(message)


def check_row(r, config, arrival):
    def exact(key, value):
        require(r[key] == ("" if value is None else str(value)), key)

    def near(key, value, tolerance=1e-7):
        actual = float(r[key])
        require(math.isfinite(actual) and abs(actual - value) <= tolerance, key)

    def integer(key, maximum=10**12):
        value = int(r[key])
        require(0 <= value <= maximum, key)
        exact(key, value)
        return value

    for key, expected in zip(FIELDS[4:19], ("buy", 10000, 10000, 100, 60, 120,
                                            12, 1000, 12, *config)):
        exact(key, expected)
    opening, qty, cap, enforce, long_cap, gross = config
    strategy = r["strategy"]
    count = integer("submitted_children", 1 if strategy == "Immediate" else 12)
    filled = integer("executed_quantity", 10000)
    residual = 10000 - filled
    exact("remaining_quantity", residual)
    near("fill_rate", filled / 10000, 1e-14)
    spent = integer("executed_notional_cents")
    require((filled == 0) == (spent == 0), "notional and quantity")
    require(filled == 0 or count > 0, "fill without submission")
    if enforce:
        require(spent <= opening, "cash limit")
    if qty is not None:
        require(filled <= count * qty, "child quantity cap")
    if cap is not None:
        require(spent <= count * cap, "child notional cap")

    # All strategies share the seed's unrestricted arrival quotes.
    exposure = 10000 * math.ceil(round(arrival * 200) / 2)
    parent_reason = None
    if long_cap is not None and long_cap < 10000:
        parent_reason = "LongPositionExceeded"
    elif gross is not None and gross < exposure:
        parent_reason = "GrossExposureExceeded"
    outcome = r["outcome"]
    require(outcome in ("parent_rejected", "child_rejected", "completed", "incomplete"),
            "unknown outcome")
    require((outcome == "parent_rejected") == bool(parent_reason), "parent admission")
    require((outcome == "completed") == (residual == 0), "completion")
    child = outcome == "child_rejected"
    exact("rejected_attempt", count if child else None)
    if parent_reason:
        exact("rejection_reason", parent_reason)
        exact("rejection_measured", 10000 if long_cap is not None else exposure)
        exact("rejection_allowed", long_cap if long_cap is not None else gross)
        require(count == filled == 0, "parent rejection accounting")
        for key in FIELDS[29:]:
            exact(key, None)
        return
    if child:
        require(count < (1 if strategy == "Immediate" else 12), "rejected attempt")
        reason = r["rejection_reason"]
        limit = {"InsufficientCash": opening - spent if enforce else None,
                 "ChildQuantityExceeded": qty, "ChildNotionalExceeded": cap,
                 "GrossExposureExceeded": gross}.get(reason)
        require(limit is not None, "inactive rejection reason")
        exact("rejection_allowed", limit)
        measured = integer("rejection_measured")
        require(measured > limit, "rejection threshold")
        if reason == "ChildQuantityExceeded":
            require(measured <= residual, "rejected quantity")
            if strategy != "POV":
                exact("rejection_measured", 10000 if strategy == "Immediate"
                      else 833 + int(count < 4))
    else:
        for key in FIELDS[25:29]:
            exact(key, None)

    trades = integer("trade_count", filled)
    require(bool(trades) == bool(filled), "trade count")
    volume = integer("external_volume")
    require(volume > 0, "expected external volume in baseline market")
    near("participation_rate", filled / volume, 1e-14)
    if strategy == "POV":
        require(filled <= volume // 10, "POV capacity")
    near("arrival_midpoint_usd", arrival, 1e-10)
    terminal = float(r["terminal_midpoint_usd"])
    for mid in (arrival, terminal):
        require(math.isfinite(mid) and 0 < mid <= 1000 and
                abs(mid*200 - round(mid*200)) < 1e-8, "invalid midpoint")
    mark = round(terminal * 200) / 2
    near("mark_cents", mark)
    cash = opening - spent
    value = filled * mark
    exact("cash_cents", cash)
    exact("position", filled)
    near("market_value_cents", value)
    near("equity_cents", cash + value)
    near("realized_pnl_cents", 0)
    near("unrealized_pnl_cents", value - spent)
    near("total_pnl_cents", value - spent)

    execution = spent / 100 - filled * arrival
    if filled:
        near("average_entry_cents", spent / filled)
        near("average_execution_price_usd", spent / (100 * filled))
        near("execution_cost_usd", execution)
        near("execution_cost_bps", execution * 10000 / (filled * arrival))
    else:
        for key in ("average_entry_cents", "average_execution_price_usd",
                    "execution_cost_usd", "execution_cost_bps"):
            exact(key, None)
    opportunity = residual * (terminal - arrival)
    near("opportunity_cost_usd", opportunity)
    near("opportunity_cost_bps", opportunity / arrival)
    near("shortfall_usd", execution + opportunity)
    near("shortfall_bps", (execution + opportunity) / arrival)


def validate(stream):
    reader = csv.DictReader(stream, strict=True)
    require(reader.fieldnames == FIELDS, "unexpected CSV header")
    controls = {}
    arrivals = {}
    totals = Counter()
    for study, setting, config in design():
        for seed in range(1, 101):
            for strategy in STRATEGIES:
                row = next(reader, None)
                require(row is not None, "truncated dataset")
                try:
                    require(None not in row and None not in row.values(), "row width")
                    key = study, setting, str(seed), strategy
                    require(tuple(row[k] for k in FIELDS[:4]) == key, "design key")
                    if study == "child-quantity" and setting == "unrestricted":
                        arrivals.setdefault(seed, float(row["arrival_midpoint_usd"]))
                    check_row(row, config, arrivals[seed])
                    if setting == "unrestricted":
                        values = tuple(row[k] for k in FIELDS[19:])
                        require(controls.setdefault((seed, strategy), values) == values,
                                "unrestricted control mismatch")
                    totals[row["outcome"]] += 1
                except ValueError as error:
                    raise ValueError(f"line {reader.line_num} {study}/{setting} "
                                     f"{seed}/{strategy}: {error}") from error
    require(next(reader, None) is None, "extra observations")
    return totals


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("csv", type=str)
    with open(parser.parse_args().csv, encoding="utf-8", newline="") as source:
        counts = validate(source)
    print(f"Validated {sum(counts.values()):,} observations", dict(counts))
