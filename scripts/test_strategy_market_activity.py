import csv
import tempfile
import unittest

from decimal import Decimal
from pathlib import Path

from validate_strategy_market_activity import (
    BASELINE_PATH,
    EXPECTED_CONFIGURATIONS,
    EXPECTED_ROWS,
    EXPECTED_SCENARIOS,
    MARKET_ACTIVITY_PATH,
    REFERENCE_PATH,
    pov_capacity_diagnostics,
    validate_market_activity_dataset,
    validate_reference_dataset,
)


def read_rows(path):
    with path.open(
        encoding="utf-8",
        newline="",
    ) as file:
        reader = csv.DictReader(file)

        return reader.fieldnames, list(reader)


def write_rows(path, columns, rows):
    with path.open(
        "w",
        encoding="utf-8",
        newline="",
    ) as file:
        writer = csv.DictWriter(
            file,
            fieldnames=columns,
            lineterminator="\n",
        )

        writer.writeheader()
        writer.writerows(rows)


def find_row(
    rows,
    rate,
    duration,
    seed,
    strategy,
):
    return next(
        row for row in rows
        if int(row["arrival_rate"]) == rate
        and int(row["execution_seconds"]) == duration
        and int(row["seed"]) == seed
        and row["strategy"] == strategy
    )


class MarketActivityValidationTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.columns, cls.original = read_rows(
            MARKET_ACTIVITY_PATH
        )

        (
            cls.reference_columns,
            cls.reference,
        ) = read_rows(REFERENCE_PATH)

        cls.groups = validate_market_activity_dataset()

    def assert_dataset_rejected(
        self,
        modify,
        expected_message,
    ):
        rows = [
            row.copy()
            for row in self.original
        ]

        modify(rows)

        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "corrupted.csv"

            write_rows(
                path,
                self.columns,
                rows,
            )

            with self.assertRaisesRegex(
                ValueError,
                expected_message,
            ):
                validate_market_activity_dataset(
                    path,
                    BASELINE_PATH,
                    REFERENCE_PATH,
                )

    def assert_reference_rejected(
        self,
        modify,
        expected_message,
    ):
        rows = [
            row.copy()
            for row in self.reference
        ]

        modify(rows)

        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "reference.csv"

            write_rows(
                path,
                self.reference_columns,
                rows,
            )

            with self.assertRaisesRegex(
                ValueError,
                expected_message,
            ):
                validate_reference_dataset(
                    self.groups,
                    path,
                )

    def test_accepts_original_dataset(self):
        self.assertEqual(
            len(self.original),
            EXPECTED_ROWS,
        )

        self.assertEqual(
            len(self.groups),
            len(EXPECTED_CONFIGURATIONS),
        )

    def test_historical_reconciliation(self):
        observations, comparable = (
            validate_reference_dataset(
                self.groups,
                REFERENCE_PATH,
            )
        )

        self.assertEqual(
            observations,
            EXPECTED_SCENARIOS,
        )

        self.assertEqual(comparable, 1500)

    def test_capacity_diagnostics(self):
        results = pov_capacity_diagnostics(
            self.groups
        )

        self.assertEqual(
            results["observations"],
            2500,
        )

        self.assertEqual(
            results["capacity_matches"],
            2500,
        )

        self.assertEqual(
            results["completion_mismatches"],
            0,
        )

    def test_rejects_missing_observation(self):
        self.assert_dataset_rejected(
            lambda rows: rows.pop(),
            "Expected 7500 rows",
        )

    def test_rejects_duplicate_observation(self):
        def modify(rows):
            rows[1] = rows[0].copy()

        self.assert_dataset_rejected(
            modify,
            "Duplicate observation",
        )

    def test_rejects_unknown_strategy(self):
        def modify(rows):
            rows[0]["strategy"] = "Unknown"

        self.assert_dataset_rejected(
            modify,
            "Unexpected strategy",
        )

    def test_rejects_invalid_seed(self):
        def modify(rows):
            rows[0]["seed"] = "999"

        self.assert_dataset_rejected(
            modify,
            "Unexpected seed",
        )

    def test_rejects_invalid_arrival_rate(self):
        def modify(rows):
            rows[0]["arrival_rate"] = "999"

        self.assert_dataset_rejected(
            modify,
            "Unexpected arrival rate",
        )

    def test_rejects_invalid_duration(self):
        def modify(rows):
            rows[0]["execution_seconds"] = "999"

        self.assert_dataset_rejected(
            modify,
            "Unexpected execution duration",
        )

    def test_rejects_invalid_parent_quantity(self):
        def modify(rows):
            rows[0]["parent_quantity"] = "50000"

        self.assert_dataset_rejected(
            modify,
            "Unexpected parent quantity",
        )

    def test_rejects_invalid_participation_target(self):
        def modify(rows):
            rows[0]["participation_bps"] = "2000"

        self.assert_dataset_rejected(
            modify,
            "Unexpected participation target",
        )

    def test_rejects_invalid_warmup(self):
        def modify(rows):
            rows[0]["warmup_seconds"] = "90"

        self.assert_dataset_rejected(
            modify,
            "Unexpected warm-up duration",
        )

    def test_rejects_quantity_conservation_failure(self):
        def modify(rows):
            current = int(rows[0]["unfilled_quantity"])

            rows[0]["unfilled_quantity"] = str(
                current + 1
            )

        self.assert_dataset_rejected(
            modify,
            "Quantity conservation failure",
        )

    def test_rejects_invalid_fill_rate(self):
        def modify(rows):
            rows[0]["fill_rate"] = "0.999"

        self.assert_dataset_rejected(
            modify,
            "Fill rate mismatch",
        )

    def test_rejects_invalid_completion_flag(self):
        def modify(rows):
            rows[0]["fully_executed"] = "1"

        self.assert_dataset_rejected(
            modify,
            "Incorrect completion flag",
        )

    def test_rejects_invalid_child_count(self):
        def modify(rows):
            rows[0]["child_order_count"] = "5"

        self.assert_dataset_rejected(
            modify,
            "Immediate execution must submit one child",
        )

    def test_rejects_impossible_trade_count(self):
        def modify(rows):
            rows[0]["trade_count"] = "999999"

        self.assert_dataset_rejected(
            modify,
            "More trades than executed shares",
        )

    def test_rejects_invalid_dollar_cost(self):
        def modify(rows):
            rows[0]["execution_cost_dollars"] = "999999"

        self.assert_dataset_rejected(
            modify,
            "Execution cost dollars mismatch",
        )

    def test_rejects_invalid_basis_point_cost(self):
        def modify(rows):
            rows[0]["execution_cost_bps"] = "999999"

        self.assert_dataset_rejected(
            modify,
            "Execution cost basis points mismatch",
        )

    def test_rejects_invalid_execution_price(self):
        def modify(rows):
            rows[0]["average_execution_price"] = "200"

        self.assert_dataset_rejected(
            modify,
            "Execution cost dollars mismatch",
        )

    def test_rejects_negative_external_volume(self):
        def modify(rows):
            rows[0]["external_traded_volume"] = "-1"

        self.assert_dataset_rejected(
            modify,
            "Negative external volume",
        )

    def test_rejects_invalid_realized_participation(self):
        def modify(rows):
            rows[0]["realized_participation_rate"] = "0.999"

        self.assert_dataset_rejected(
            modify,
            "Realized participation mismatch",
        )

    def test_rejects_one_share_capacity_violation(self):
        def modify(rows):
            row = find_row(
                rows,
                10,
                15,
                1,
                "POV",
            )

            executed = int(row["executed_quantity"])

            volume = executed * 10 - 1

            row["external_traded_volume"] = str(
                volume
            )

            row["realized_participation_rate"] = str(
                Decimal(executed) / Decimal(volume)
            )

        self.assert_dataset_rejected(
            modify,
            "POV exceeded cumulative participation target",
        )

    def test_rejects_cross_duration_inconsistency(self):
        def modify(rows):
            row = find_row(
                rows,
                100,
                60,
                1,
                "Immediate",
            )

            row["trade_count"] = str(
                int(row["trade_count"]) + 1
            )

        self.assert_dataset_rejected(
            modify,
            "Immediate execution changed across durations",
        )

    def test_rejects_embedded_baseline_mismatch(self):
        def modify(rows):
            row = find_row(
                rows,
                100,
                120,
                1,
                "TWAP",
            )

            row["trade_count"] = str(
                int(row["trade_count"]) + 1
            )

        self.assert_dataset_rejected(
            modify,
            "Embedded baseline mismatch",
        )

    def test_rejects_duplicate_historical_scenario(self):
        def modify(rows):
            rows[1] = rows[0].copy()

        self.assert_reference_rejected(
            modify,
            "Duplicate historical scenario",
        )

    def test_rejects_historical_quantity_mismatch(self):
        def modify(rows):
            rows[0]["immediate_executed_quantity"] = "1"

        self.assert_reference_rejected(
            modify,
            "Historical immediate executed_quantity mismatch",
        )

    def test_rejects_historical_trade_count_mismatch(self):
        def modify(rows):
            rows[0]["twap_trade_count"] = "999999"

        self.assert_reference_rejected(
            modify,
            "Historical twap trade_count mismatch",
        )

    def test_rejects_historical_cost_mismatch(self):
        def modify(rows):
            rows[0]["immediate_cost_dollars"] = "999999"

        self.assert_reference_rejected(
            modify,
            "Historical immediate cost_dollars",
        )

    def test_rejects_historical_midpoint_mismatch(self):
        def modify(rows):
            rows[0]["arrival_midpoint"] = "200"

        self.assert_reference_rejected(
            modify,
            "Historical arrival midpoint",
        )

    def test_rejects_historical_savings_mismatch(self):
        def modify(rows):
            row = next(
                row for row in rows
                if row["both_fully_filled"] == "1"
            )

            row["savings_dollars"] = "999999"

        self.assert_reference_rejected(
            modify,
            "Historical savings_dollars",
        )

    def test_rejects_savings_on_incomplete_pair(self):
        def modify(rows):
            row = next(
                row for row in rows
                if row["both_fully_filled"] == "0"
            )

            row["savings_dollars"] = "10"
            row["savings_bps"] = "1"

        self.assert_reference_rejected(
            modify,
            "Historical savings present for incomplete pair",
        )


if __name__ == "__main__":
    unittest.main()