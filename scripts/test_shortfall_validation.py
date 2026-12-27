"""Regression tests for independent shortfall validation."""

import csv
import tempfile
import unittest

from decimal import Decimal
from pathlib import Path

import validate_strategy_shortfall as v


class ShortfallValidationTests(unittest.TestCase):

    def setUp(self):
        temporary_directory = tempfile.TemporaryDirectory()

        self.addCleanup(
            temporary_directory.cleanup
        )

        self.directory = Path(
            temporary_directory.name
        )

        self.path = (
            self.directory / "strategy_baseline.csv"
        )

        self.reference_path = (
            self.directory / "reference.csv"
        )

        self.rows = []

        for seed in range(1, 101):
            for strategy, children in zip(
                v.STRATEGIES,
                (1, 12, 8),
                strict=True,
            ):
                values = [
                    seed,
                    strategy,
                    "Buy",
                    10000,
                    60,
                    120,
                    100,
                    12,
                    12,
                    1000,
                    6000,
                    4000,
                    children,
                    20,
                    "0.6",
                    0,
                    100,
                    "100.05",
                    300,
                    5,
                    100000,
                    "0.06",
                    "100.20",
                    800,
                    8,
                    1100,
                    11,
                ]

                self.rows.append(
                    dict(
                        zip(
                            v.EXPECTED_COLUMNS,
                            values,
                            strict=True,
                        )
                    )
                )

        self.write_dataset(
            self.reference_path,
            v.STANDARD_COLUMNS,
        )

    def write_dataset(self, path, fields):
        with path.open(
            "w",
            newline="",
            encoding="utf-8",
        ) as file:
            writer = csv.DictWriter(
                file,
                fieldnames=fields,
                extrasaction="ignore",
            )

            writer.writeheader()
            writer.writerows(self.rows)

    def validate(self):
        self.write_dataset(
            self.path,
            v.EXPECTED_COLUMNS,
        )

        return v.validate_dataset(
            self.path,
            self.reference_path,
        )

    def test_valid_partial_orders(self):
        statistics = self.validate()

        self.assertEqual(
            statistics["observations"],
            300,
        )

        self.assertEqual(
            statistics["partial"],
            300,
        )

        self.assertEqual(
            statistics["available_shortfall"],
            300,
        )

        self.assertEqual(
            statistics["missing_shortfall"],
            0,
        )

    def test_missing_observation(self):
        self.rows.pop()

        with self.assertRaisesRegex(
            v.ValidationError,
            "expected 300",
        ):
            self.validate()

    def test_extra_observation(self):
        self.rows.append(
            self.rows[0].copy()
        )

        with self.assertRaisesRegex(
            v.ValidationError,
            "expected 300",
        ):
            self.validate()

    def test_duplicate_experiment_key(self):
        self.rows[1] = self.rows[0].copy()

        with self.assertRaisesRegex(
            v.ValidationError,
            "Duplicate",
        ):
            self.validate()

    def test_unexpected_seed(self):
        self.rows[0]["seed"] = 999

        with self.assertRaisesRegex(
            v.ValidationError,
            "Unexpected experiment key",
        ):
            self.validate()

    def test_unexpected_strategy(self):
        self.rows[0]["strategy"] = "Unknown"

        with self.assertRaisesRegex(
            v.ValidationError,
            "Unknown strategy",
        ):
            self.validate()

    def test_unexpected_participation_configuration(self):
        self.rows[0]["participation_bps"] = 2500

        with self.assertRaisesRegex(
            v.ValidationError,
            "Unexpected experiment key",
        ):
            self.validate()

    def test_changed_reference_measurement(self):
        self.rows[0]["trade_count"] = 21

        with self.assertRaisesRegex(
            v.ValidationError,
            "Original field changed",
        ):
            self.validate()

    def test_quantity_conservation_failure(self):
        self.rows[0]["unfilled_quantity"] = 3999

        with self.assertRaisesRegex(
            v.ValidationError,
            "quantity conservation",
        ):
            self.validate()

    def test_negative_executed_quantity(self):
        self.rows[0]["executed_quantity"] = -1

        with self.assertRaisesRegex(
            v.ValidationError,
            "cannot be negative",
        ):
            self.validate()

    def test_incorrect_completion_indicator(self):
        self.rows[0]["fully_executed"] = 1

        with self.assertRaisesRegex(
            v.ValidationError,
            "Completion indicator",
        ):
            self.validate()

    def test_nonbinary_completion_indicator(self):
        self.rows[0]["fully_executed"] = 2

        with self.assertRaisesRegex(
            v.ValidationError,
            "must be binary",
        ):
            self.validate()

    def test_incorrect_fill_rate(self):
        self.rows[0]["fill_rate"] = "0.7"

        with self.assertRaisesRegex(
            v.ValidationError,
            "fill_rate mismatch",
        ):
            self.validate()

    def test_invalid_immediate_child_count(self):
        self.rows[0]["child_order_count"] = 2

        with self.assertRaisesRegex(
            v.ValidationError,
            "Immediate execution",
        ):
            self.validate()

    def test_invalid_twap_child_count(self):
        self.rows[1]["child_order_count"] = 11

        with self.assertRaisesRegex(
            v.ValidationError,
            "TWAP child count",
        ):
            self.validate()

    def test_invalid_pov_child_count(self):
        self.rows[2]["child_order_count"] = 13

        with self.assertRaisesRegex(
            v.ValidationError,
            "POV child count",
        ):
            self.validate()

    def test_pov_execution_exceeds_capacity(self):
        self.rows[2].update(
            external_traded_volume=50000,
            realized_participation_rate="0.12",
        )

        with self.assertRaisesRegex(
            v.ValidationError,
            "capacity",
        ):
            self.validate()

    def test_incorrect_realized_participation(self):
        self.rows[2]["realized_participation_rate"] = "0.09"

        with self.assertRaisesRegex(
            v.ValidationError,
            "realized_participation_rate mismatch",
        ):
            self.validate()

    def test_corrupted_financial_measurements(self):
        fields = (
            "execution_cost_dollars",
            "execution_cost_bps",
            "opportunity_cost_dollars",
            "opportunity_cost_bps",
            "implementation_shortfall_dollars",
            "implementation_shortfall_bps",
        )

        for field in fields:
            with self.subTest(field=field):
                original = self.rows[0][field]

                self.rows[0][field] = 999

                with self.assertRaisesRegex(
                    v.ValidationError,
                    field,
                ):
                    self.validate()

                self.rows[0][field] = original

    def test_missing_required_shortfall(self):
        self.rows[0][
            "implementation_shortfall_dollars"
        ] = ""

        with self.assertRaisesRegex(
            v.ValidationError,
            "implementation_shortfall_dollars",
        ):
            self.validate()

    def test_inconsistent_terminal_price(self):
        self.rows[0]["terminal_midpoint"] = "101.00"

        with self.assertRaisesRegex(
            v.ValidationError,
            "opportunity_cost_dollars",
        ):
            self.validate()

    def test_inconsistent_average_execution_price(self):
        self.rows[0][
            "average_execution_price"
        ] = "100.25"

        with self.assertRaisesRegex(
            v.ValidationError,
            "execution_cost_dollars",
        ):
            self.validate()

    def test_nonfinite_financial_values(self):
        for value in ("NaN", "Infinity", "-Infinity"):
            with self.subTest(value=value):
                self.rows[0]["terminal_midpoint"] = value

                with self.assertRaisesRegex(
                    v.ValidationError,
                    "non-finite",
                ):
                    self.validate()

    def test_negative_terminal_price(self):
        self.rows[0]["terminal_midpoint"] = "-100.00"

        with self.assertRaisesRegex(
            v.ValidationError,
            "terminal_midpoint must be positive",
        ):
            self.validate()

    def test_mismatched_arrival_benchmark(self):
        self.rows[1].update(
            arrival_midpoint=200,
            average_execution_price=200,
            terminal_midpoint=200,
            execution_cost_dollars=0,
            execution_cost_bps=0,
        )

        for field in v.SHORTFALL_COLUMNS[1:]:
            self.rows[1][field] = 0

        with self.assertRaisesRegex(
            v.ValidationError,
            "matched_arrival_midpoint",
        ):
            self.validate()

    def test_missing_terminal_benchmark_is_supported(self):
        for field in v.SHORTFALL_COLUMNS:
            self.rows[0][field] = ""

        statistics = self.validate()

        self.assertEqual(
            statistics["missing_terminal"],
            1,
        )

        self.assertEqual(
            statistics["missing_shortfall"],
            1,
        )

        self.assertEqual(
            statistics["available_shortfall"],
            299,
        )

    def test_missing_terminal_cannot_imply_zero_shortfall(self):
        for field in v.SHORTFALL_COLUMNS:
            self.rows[0][field] = ""

        self.rows[0][
            "implementation_shortfall_dollars"
        ] = 0

        with self.assertRaisesRegex(
            v.ValidationError,
            "implementation_shortfall",
        ):
            self.validate()

    def test_missing_terminal_cannot_imply_zero_opportunity(self):
        for field in v.SHORTFALL_COLUMNS:
            self.rows[0][field] = ""

        self.rows[0][
            "opportunity_cost_dollars"
        ] = 0

        with self.assertRaisesRegex(
            v.ValidationError,
            "opportunity_cost_dollars",
        ):
            self.validate()

    def test_buy_shortfall_reconstruction(self):
        result = v.reconstruct_financial_metrics(
            side="Buy",
            requested=1000,
            executed=600,
            arrival=Decimal("100"),
            average=Decimal("100.05"),
            terminal=Decimal("100.20"),
        )

        self.assertEqual(
            result["execution_cost_dollars"],
            Decimal("30"),
        )

        self.assertEqual(
            result["opportunity_cost_dollars"],
            Decimal("80"),
        )

        self.assertEqual(
            result["implementation_shortfall_dollars"],
            Decimal("110"),
        )

        self.assertEqual(
            result["implementation_shortfall_bps"],
            Decimal("11"),
        )

    def test_sell_shortfall_reconstruction(self):
        result = v.reconstruct_financial_metrics(
            side="Sell",
            requested=1000,
            executed=600,
            arrival=Decimal("100"),
            average=Decimal("99.95"),
            terminal=Decimal("99.80"),
        )

        self.assertEqual(
            result["execution_cost_dollars"],
            Decimal("30"),
        )

        self.assertEqual(
            result["opportunity_cost_dollars"],
            Decimal("80"),
        )

        self.assertEqual(
            result["implementation_shortfall_dollars"],
            Decimal("110"),
        )

        self.assertEqual(
            result["implementation_shortfall_bps"],
            Decimal("11"),
        )

    def test_favorable_price_movement(self):
        result = v.reconstruct_financial_metrics(
            side="Buy",
            requested=1000,
            executed=600,
            arrival=Decimal("100"),
            average=Decimal("100.05"),
            terminal=Decimal("99.80"),
        )

        self.assertEqual(
            result["opportunity_cost_dollars"],
            Decimal("-80"),
        )

        self.assertEqual(
            result["implementation_shortfall_dollars"],
            Decimal("-50"),
        )

        self.assertEqual(
            result["implementation_shortfall_bps"],
            Decimal("-5"),
        )

    def test_completely_unfilled_order(self):
        result = v.reconstruct_financial_metrics(
            side="Buy",
            requested=1000,
            executed=0,
            arrival=Decimal("100"),
            average=None,
            terminal=Decimal("101"),
        )

        self.assertIsNone(
            result["execution_cost_dollars"]
        )

        self.assertEqual(
            result["opportunity_cost_dollars"],
            Decimal("1000"),
        )

        self.assertEqual(
            result["implementation_shortfall_bps"],
            Decimal("100"),
        )

    def test_full_fill_without_terminal_price(self):
        result = v.reconstruct_financial_metrics(
            side="Buy",
            requested=1000,
            executed=1000,
            arrival=Decimal("100"),
            average=Decimal("100.05"),
            terminal=None,
        )

        self.assertEqual(
            result["opportunity_cost_dollars"],
            Decimal("0"),
        )

        self.assertEqual(
            result["implementation_shortfall_dollars"],
            Decimal("50"),
        )

        self.assertEqual(
            result["implementation_shortfall_bps"],
            Decimal("5"),
        )

    def test_half_cent_terminal_price(self):
        result = v.reconstruct_financial_metrics(
            side="Buy",
            requested=1000,
            executed=500,
            arrival=Decimal("100"),
            average=Decimal("100"),
            terminal=Decimal("100.005"),
        )

        self.assertEqual(
            result["opportunity_cost_dollars"],
            Decimal("2.5"),
        )

        self.assertEqual(
            result["implementation_shortfall_bps"],
            Decimal("0.25"),
        )

    def test_parent_notional_normalization(self):
        result = v.reconstruct_financial_metrics(
            side="Buy",
            requested=1000,
            executed=250,
            arrival=Decimal("100"),
            average=Decimal("100.10"),
            terminal=Decimal("100.20"),
        )

        self.assertEqual(
            result["execution_cost_bps"],
            Decimal("10"),
        )

        self.assertEqual(
            result["opportunity_cost_bps"],
            Decimal("15"),
        )

        self.assertEqual(
            result["implementation_shortfall_bps"],
            Decimal("17.5"),
        )


if __name__ == "__main__":
    unittest.main()