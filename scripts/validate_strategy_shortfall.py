"""Independently validate RiskBook implementation shortfall datasets."""

import argparse
import csv
import sys

from collections import Counter
from decimal import Decimal, InvalidOperation, getcontext
from itertools import product
from pathlib import Path


getcontext().prec = 50


PROJECT_ROOT = Path(__file__).resolve().parents[1]

DEFAULT_DIRECTORY = (
    PROJECT_ROOT
    / "build-clean-release"
    / "shortfall-expanded"
)

DEFAULT_REFERENCE_DIRECTORY = (
    PROJECT_ROOT
    / "build-clean-release"
    / "shortfall-reference"
)


ZERO = Decimal("0")
ONE = Decimal("1")
BPS = Decimal("10000")

ABSOLUTE_TOLERANCE = Decimal("1e-8")
RELATIVE_TOLERANCE = Decimal("1e-10")


STRATEGIES = (
    "Immediate",
    "TWAP",
    "POV",
)

SEEDS = range(1, 101)


STANDARD_COLUMNS = (
    "seed",
    "strategy",
    "side",
    "parent_quantity",
    "warmup_seconds",
    "execution_seconds",
    "arrival_rate",
    "twap_slices",
    "pov_observations",
    "participation_bps",
    "executed_quantity",
    "unfilled_quantity",
    "child_order_count",
    "trade_count",
    "fill_rate",
    "fully_executed",
    "arrival_midpoint",
    "average_execution_price",
    "execution_cost_dollars",
    "execution_cost_bps",
    "external_traded_volume",
    "realized_participation_rate",
)


SHORTFALL_COLUMNS = (
    "terminal_midpoint",
    "opportunity_cost_dollars",
    "opportunity_cost_bps",
    "implementation_shortfall_dollars",
    "implementation_shortfall_bps",
)


EXPECTED_COLUMNS = STANDARD_COLUMNS + SHORTFALL_COLUMNS


EXPECTED_ROWS = {
    "strategy_baseline.csv": 300,
    "strategy_participation.csv": 2700,
    "strategy_participation_boundary.csv": 4800,
    "strategy_order_size.csv": 2700,
    "strategy_market_activity.csv": 7500,
}


PARTICIPATION_RATES = (
    100,
    250,
    500,
    600,
    650,
    750,
    1000,
    1500,
    2500,
)


BOUNDARY_RATES = tuple(range(600, 751, 10))


ORDER_QUANTITIES = (
    100,
    250,
    500,
    1000,
    2500,
    5000,
    10000,
    25000,
    50000,
)


ARRIVAL_RATES = (
    10,
    25,
    50,
    100,
    200,
)


EXECUTION_DURATIONS = (
    15,
    30,
    60,
    120,
    240,
)

class ValidationError(ValueError):
    """Raised when an exported research observation is invalid."""


def parse_integer(row, field):
    raw = row[field]

    try:
        value = int(raw)
    except (ValueError, TypeError) as exc:
        raise ValidationError(
            f"{field} must be an integer, received {raw!r}"
        ) from exc

    if str(value) != raw:
        raise ValidationError(
            f"{field} has invalid integer formatting: {raw!r}"
        )

    return value


def parse_decimal(row, field, optional=False):
    raw = row[field]

    if raw == "":
        if optional:
            return None

        raise ValidationError(
            f"{field} cannot be empty"
        )

    try:
        value = Decimal(raw)
    except (InvalidOperation, TypeError, ValueError) as exc:
        raise ValidationError(
            f"{field} contains an invalid number: {raw!r}"
        ) from exc

    if not value.is_finite():
        raise ValidationError(
            f"{field} contains a non-finite value"
        )

    return value


def require_close(actual, expected, field):
    difference = abs(actual - expected)

    tolerance = max(
        ABSOLUTE_TOLERANCE,
        RELATIVE_TOLERANCE * max(
            abs(actual),
            abs(expected),
        ),
    )

    if difference > tolerance:
        raise ValidationError(
            f"{field} mismatch: "
            f"expected {expected}, received {actual}"
        )


def require_optional_close(actual, expected, field):
    if expected is None:
        if actual is not None:
            raise ValidationError(
                f"{field} should be unavailable"
            )

        return

    if actual is None:
        raise ValidationError(
            f"{field} unexpectedly unavailable"
        )

    require_close(
        actual,
        expected,
        field,
    )


def require_positive_price(value, field):
    if value is not None and value <= ZERO:
        raise ValidationError(
            f"{field} must be positive"
        )

def expected_configurations(filename):
    baseline = (10000, 120, 100, 1000)

    if filename == "strategy_baseline.csv":
        return {baseline}

    if filename == "strategy_participation.csv":
        return {
            (10000, 120, 100, rate)
            for rate in PARTICIPATION_RATES
        }

    if filename == "strategy_participation_boundary.csv":
        return {
            (10000, 120, 100, rate)
            for rate in BOUNDARY_RATES
        }

    if filename == "strategy_order_size.csv":
        return {
            (quantity, 120, 100, 1000)
            for quantity in ORDER_QUANTITIES
        }

    if filename == "strategy_market_activity.csv":
        return {
            (10000, duration, rate, 1000)
            for rate, duration in product(
                ARRIVAL_RATES,
                EXECUTION_DURATIONS,
            )
        }

    raise ValidationError(
        f"Unknown dataset: {filename}"
    )


def expected_observation_keys(filename):
    return {
        (configuration, seed, strategy)
        for configuration, seed, strategy in product(
            expected_configurations(filename),
            SEEDS,
            STRATEGIES,
        )
    }


def observation_key(row):
    configuration = (
        parse_integer(row, "parent_quantity"),
        parse_decimal(row, "execution_seconds"),
        parse_decimal(row, "arrival_rate"),
        parse_integer(row, "participation_bps"),
    )

    return (
        configuration,
        parse_integer(row, "seed"),
        row["strategy"],
    )


def validate_configuration(row):
    if row["strategy"] not in STRATEGIES:
        raise ValidationError(
            f"Unknown strategy: {row['strategy']}"
        )

    if row["side"] != "Buy":
        raise ValidationError(
            "Existing experimental datasets require Buy orders"
        )

    if parse_decimal(row, "warmup_seconds") != Decimal("60"):
        raise ValidationError(
            "Unexpected warm-up duration"
        )

    if parse_integer(row, "twap_slices") != 12:
        raise ValidationError(
            "Unexpected TWAP slice count"
        )

    if parse_integer(row, "pov_observations") != 12:
        raise ValidationError(
            "Unexpected POV observation count"
        )

    participation = parse_integer(
        row,
        "participation_bps",
    )

    if not 1 <= participation <= 10000:
        raise ValidationError(
            "Invalid participation target"
        )

def validate_execution(row):
    requested = parse_integer(
        row,
        "parent_quantity",
    )

    executed = parse_integer(
        row,
        "executed_quantity",
    )

    unfilled = parse_integer(
        row,
        "unfilled_quantity",
    )

    if requested <= 0:
        raise ValidationError(
            "Parent quantity must be positive"
        )

    if executed < 0 or unfilled < 0:
        raise ValidationError(
            "Execution quantities cannot be negative"
        )

    if executed + unfilled != requested:
        raise ValidationError(
            "Parent quantity conservation failed"
        )

    completion = parse_integer(
        row,
        "fully_executed",
    )

    if completion not in (0, 1):
        raise ValidationError(
            "Completion indicator must be binary"
        )

    if completion != int(unfilled == 0):
        raise ValidationError(
            "Completion indicator disagrees with unfilled quantity"
        )

    fill_rate = parse_decimal(
        row,
        "fill_rate",
    )

    if not ZERO <= fill_rate <= ONE:
        raise ValidationError(
            "Fill rate outside valid range"
        )

    expected_fill_rate = (
        Decimal(executed) / Decimal(requested)
    )

    require_close(
        fill_rate,
        expected_fill_rate,
        "fill_rate",
    )

    children = parse_integer(
        row,
        "child_order_count",
    )

    trades = parse_integer(
        row,
        "trade_count",
    )

    if children < 0 or trades < 0:
        raise ValidationError(
            "Negative child order or trade count"
        )

    if executed > 0 and (children == 0 or trades == 0):
        raise ValidationError(
            "Executed shares require child orders and trades"
        )

    if executed == 0 and trades != 0:
        raise ValidationError(
            "Zero execution cannot contain trades"
        )

    if trades > executed:
        raise ValidationError(
            "Trade count exceeds executed shares"
        )

    strategy = row["strategy"]

    if strategy == "Immediate" and children != 1:
        raise ValidationError(
            "Immediate execution requires one child order"
        )

    if strategy == "TWAP":
        slices = parse_integer(row, "twap_slices")

        if children != slices:
            raise ValidationError(
                "TWAP child count disagrees with slice count"
            )

    if strategy == "POV":
        observations = parse_integer(
            row,
            "pov_observations",
        )

        if children > observations:
            raise ValidationError(
                "POV child count exceeds observation count"
            )

    external_volume = parse_integer(
        row,
        "external_traded_volume",
    )

    if external_volume < 0:
        raise ValidationError(
            "External volume cannot be negative"
        )

    participation = parse_decimal(
        row,
        "realized_participation_rate",
        optional=True,
    )

    expected_participation = None

    if external_volume > 0:
        expected_participation = (
            Decimal(executed) / Decimal(external_volume)
        )

    require_optional_close(
        participation,
        expected_participation,
        "realized_participation_rate",
    )

    if strategy == "POV":
        target = parse_integer(
            row,
            "participation_bps",
        )

        capacity = min(
            requested,
            external_volume * target // 10000,
        )

        if executed > capacity:
            raise ValidationError(
                "POV execution exceeds participation capacity"
            )

    return requested, executed, unfilled

def reconstruct_financial_metrics(
    side,
    requested,
    executed,
    arrival,
    average,
    terminal,
):
    if side not in ("Buy", "Sell"):
        raise ValidationError(
            f"Invalid execution side: {side}"
        )

    if requested <= 0:
        raise ValidationError(
            "Requested quantity must be positive"
        )

    if not 0 <= executed <= requested:
        raise ValidationError(
            "Invalid executed quantity"
        )

    require_positive_price(
        arrival,
        "arrival_midpoint",
    )

    require_positive_price(
        average,
        "average_execution_price",
    )

    require_positive_price(
        terminal,
        "terminal_midpoint",
    )

    if executed == 0 and average is not None:
        raise ValidationError(
            "Unfilled order cannot have an average execution price"
        )

    if executed > 0 and average is None:
        raise ValidationError(
            "Executed order requires an average execution price"
        )

    direction = ONE if side == "Buy" else -ONE

    quantity = Decimal(requested)
    filled = Decimal(executed)
    residual = quantity - filled

    execution_dollars = None
    execution_bps = None

    opportunity_dollars = None
    opportunity_bps = None

    shortfall_dollars = None
    shortfall_bps = None

    if arrival is not None and average is not None:
        execution_dollars = (
            direction * filled * (average - arrival)
        )

        execution_bps = (
            direction
            * (average - arrival)
            / arrival
            * BPS
        )

    if residual == ZERO:
        opportunity_dollars = ZERO

    elif arrival is not None and terminal is not None:
        opportunity_dollars = (
            direction * residual * (terminal - arrival)
        )

    if arrival is not None:
        benchmark_notional = quantity * arrival

        if opportunity_dollars is not None:
            opportunity_bps = (
                opportunity_dollars
                / benchmark_notional
                * BPS
            )

        if residual == ZERO or terminal is not None:
            executed_value = (
                filled * average
                if average is not None
                else ZERO
            )

            residual_value = (
                residual * terminal
                if terminal is not None
                else ZERO
            )

            shortfall_dollars = direction * (
                executed_value
                + residual_value
                - benchmark_notional
            )

            shortfall_bps = (
                shortfall_dollars
                / benchmark_notional
                * BPS
            )

    return {
        "execution_cost_dollars": execution_dollars,
        "execution_cost_bps": execution_bps,
        "opportunity_cost_dollars": opportunity_dollars,
        "opportunity_cost_bps": opportunity_bps,
        "implementation_shortfall_dollars": shortfall_dollars,
        "implementation_shortfall_bps": shortfall_bps,
    }

def validate_financial_metrics(
    row,
    requested,
    executed,
):
    arrival = parse_decimal(
        row,
        "arrival_midpoint",
        optional=True,
    )

    average = parse_decimal(
        row,
        "average_execution_price",
        optional=True,
    )

    terminal = parse_decimal(
        row,
        "terminal_midpoint",
        optional=True,
    )

    expected = reconstruct_financial_metrics(
        side=row["side"],
        requested=requested,
        executed=executed,
        arrival=arrival,
        average=average,
        terminal=terminal,
    )

    for field, expected_value in expected.items():
        actual = parse_decimal(
            row,
            field,
            optional=True,
        )

        require_optional_close(
            actual,
            expected_value,
            field,
        )

    shortfall = expected[
        "implementation_shortfall_dollars"
    ]

    opportunity = expected[
        "opportunity_cost_dollars"
    ]

    if shortfall is not None:
        execution = expected[
            "execution_cost_dollars"
        ]

        if execution is None:
            execution = ZERO

        require_close(
            shortfall,
            execution + opportunity,
            "shortfall_decomposition",
        )

    return expected

def read_dataset(path, expected_columns):
    with path.open(
        encoding="utf-8",
        newline="",
    ) as file:
        reader = csv.reader(file, strict=True)

        header = next(reader, None)

        if header != list(expected_columns):
            raise ValidationError(
                f"Unexpected CSV header in {path.name}"
            )

        rows = []

        for line, values in enumerate(reader, start=2):
            if len(values) != len(expected_columns):
                raise ValidationError(
                    f"{path.name}, line {line}: "
                    f"expected {len(expected_columns)} fields, "
                    f"received {len(values)}"
                )

            rows.append(
                dict(
                    zip(
                        expected_columns,
                        values,
                        strict=True,
                    )
                )
            )

    return rows


def validate_dataset(path, reference_path):
    filename = path.name

    if filename not in EXPECTED_ROWS:
        raise ValidationError(
            f"Unexpected dataset: {filename}"
        )

    rows = read_dataset(
        path,
        EXPECTED_COLUMNS,
    )

    reference = read_dataset(
        reference_path,
        STANDARD_COLUMNS,
    )

    expected_count = EXPECTED_ROWS[filename]

    if len(rows) != expected_count:
        raise ValidationError(
            f"{filename}: expected {expected_count} observations, "
            f"received {len(rows)}"
        )

    if len(reference) != expected_count:
        raise ValidationError(
            f"Incorrect reference size for {filename}"
        )

    expected_keys = expected_observation_keys(
        filename
    )

    observed_keys = set()

    arrival_prices = {}

    statistics = Counter()

    for line, (row, original) in enumerate(
        zip(rows, reference, strict=True),
        start=2,
    ):
        try:
            validate_configuration(row)

            key = observation_key(row)

            if key not in expected_keys:
                raise ValidationError(
                    f"Unexpected experiment key: {key}"
                )

            if key in observed_keys:
                raise ValidationError(
                    f"Duplicate experiment key: {key}"
                )

            observed_keys.add(key)

            requested, executed, unfilled = (
                validate_execution(row)
            )

            financial = validate_financial_metrics(
                row,
                requested,
                executed,
            )

            match_key = key[:2]

            arrival = parse_decimal(
                row,
                "arrival_midpoint",
                optional=True,
            )

            if match_key in arrival_prices:
                require_optional_close(
                    arrival,
                    arrival_prices[match_key],
                    "matched_arrival_midpoint",
                )
            else:
                arrival_prices[match_key] = arrival

            for field in STANDARD_COLUMNS:
                if row[field] != original[field]:
                    raise ValidationError(
                        f"Original field changed: {field}"
                    )

            statistics["observations"] += 1

            statistics[row["strategy"]] += 1

            if unfilled == 0:
                statistics["completed"] += 1
            elif executed == 0:
                statistics["unfilled"] += 1
            else:
                statistics["partial"] += 1

            if arrival is None:
                statistics["missing_arrival"] += 1

            if row["terminal_midpoint"] == "":
                statistics["missing_terminal"] += 1

            shortfall = financial[
                "implementation_shortfall_dollars"
            ]

            if shortfall is None:
                statistics["missing_shortfall"] += 1
            else:
                statistics["available_shortfall"] += 1

            opportunity = financial[
                "opportunity_cost_dollars"
            ]

            if opportunity is not None:
                if opportunity > ZERO:
                    statistics["positive_opportunity"] += 1
                elif opportunity < ZERO:
                    statistics["negative_opportunity"] += 1
                else:
                    statistics["zero_opportunity"] += 1

        except ValidationError as exc:
            raise ValidationError(
                f"{filename}, line {line}: {exc}"
            ) from exc

    if observed_keys != expected_keys:
        raise ValidationError(
            f"{filename}: incomplete experimental coverage"
        )

    return statistics

def print_statistics(statistics):
    fields = (
        "observations",
        "Immediate",
        "TWAP",
        "POV",
        "completed",
        "partial",
        "unfilled",
        "missing_arrival",
        "missing_terminal",
        "available_shortfall",
        "missing_shortfall",
        "positive_opportunity",
        "negative_opportunity",
        "zero_opportunity",
    )

    for field in fields:
        print(f"{field}: {statistics[field]:,}")


def validate_all(directory, reference_directory):
    combined = Counter()

    for filename in EXPECTED_ROWS:
        print(f"\n=== {filename} ===")

        statistics = validate_dataset(
            directory / filename,
            reference_directory / filename,
        )

        print_statistics(statistics)

        combined.update(statistics)

        print("Validation passed.")

    expected_total = sum(EXPECTED_ROWS.values())

    if combined["observations"] != expected_total:
        raise ValidationError(
            "Combined observation count mismatch"
        )

    for strategy in STRATEGIES:
        if combined[strategy] != expected_total // 3:
            raise ValidationError(
                f"Unexpected observation count for {strategy}"
            )

    return combined


def main():
    parser = argparse.ArgumentParser(
        description=(
            "Validate RiskBook implementation shortfall "
            "research datasets."
        )
    )

    parser.add_argument(
        "--directory",
        type=Path,
        default=DEFAULT_DIRECTORY,
        help="Directory containing expanded research datasets",
    )

    parser.add_argument(
        "--reference-directory",
        type=Path,
        default=DEFAULT_REFERENCE_DIRECTORY,
        help="Directory containing standard research datasets",
    )

    arguments = parser.parse_args()

    try:
        statistics = validate_all(
            arguments.directory,
            arguments.reference_directory,
        )

        print("\n=== Overall Financial Validation ===")

        print_statistics(statistics)

        print(
            "\nAll implementation shortfall datasets passed "
            "independent validation."
        )

        return 0

    except (
        ValidationError,
        OSError,
        csv.Error,
        UnicodeError,
        InvalidOperation,
    ) as exc:
        print(
            f"Validation failed: {exc}",
            file=sys.stderr,
        )

        return 1


if __name__ == "__main__":
    sys.exit(main())