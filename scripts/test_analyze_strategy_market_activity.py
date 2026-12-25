"""Regression tests for market activity statistical analysis."""

from collections import Counter
from copy import deepcopy
from pathlib import Path
from tempfile import TemporaryDirectory
from unittest.mock import patch

import contextlib
import csv
import io
import statistics
import unittest

from scipy.stats import binomtest

import analyze_strategy_market_activity as analysis


class MarketActivityAnalysisTests(unittest.TestCase):

    @classmethod
    def setUpClass(cls):
        with contextlib.redirect_stdout(io.StringIO()):
            cls.groups = (
                analysis.validate_market_activity_dataset()
            )

            cls.results = analysis.analyze_market_activity(
                cls.groups
            )

        cls.strategies = cls.results["strategy_summary"]

        cls.comparisons = cls.results["pairwise_summary"]

        cls.pairs = cls.results["paired_observations"]

        cls.configurations = cls.results[
            "configuration_summary"
        ]

        cls.diagnostics = cls.results[
            "pov_capacity_diagnostics"
        ]

    def test_valid_analysis(self):
        analysis.validate_analysis(self.results)

    def test_output_dataset_names(self):
        self.assertEqual(
            set(self.results),
            {
                "strategy_summary",
                "pairwise_summary",
                "paired_observations",
                "configuration_summary",
                "pov_capacity_diagnostics",
            },
        )

    def test_output_row_counts(self):
        expected = {
            "strategy_summary": 75,
            "pairwise_summary": 75,
            "paired_observations": 2700,
            "configuration_summary": 25,
            "pov_capacity_diagnostics": 2500,
        }

        for name, count in expected.items():
            with self.subTest(dataset=name):
                self.assertEqual(
                    len(self.results[name]),
                    count,
                )

    def test_configuration_coverage(self):
        expected = {
            (rate, duration)
            for rate in (10, 25, 50, 100, 200)
            for duration in (15, 30, 60, 120, 240)
        }

        observed = {
            (
                row["arrival_rate"],
                row["execution_seconds"],
            )
            for row in self.configurations
        }

        self.assertEqual(observed, expected)

    def test_expected_event_counts(self):
        for rows in self.results.values():
            for row in rows:
                self.assertEqual(
                    row["expected_events"],
                    row["arrival_rate"]
                    * row["execution_seconds"],
                )

    def test_total_completions(self):
        counts = Counter()

        for row in self.strategies:
            counts[row["strategy"]] += (
                row["completed_orders"]
            )

        self.assertEqual(
            counts,
            {
                "Immediate": 1500,
                "TWAP": 2065,
                "POV": 600,
            },
        )

    def test_completion_accounting(self):
        for row in self.strategies:
            self.assertEqual(
                row["completed_orders"]
                + row["incomplete_orders"],
                100,
            )

            self.assertAlmostEqual(
                row["completion_rate"],
                row["completed_orders"] / 100,
            )

    def test_quantity_conservation(self):
        for row in self.strategies:
            self.assertAlmostEqual(
                row["mean_executed_quantity"]
                + row["mean_unfilled_quantity"],
                10000,
            )

    def test_fill_rate_consistency(self):
        for row in self.strategies:
            self.assertAlmostEqual(
                row["mean_fill_rate"],
                row["mean_executed_quantity"] / 10000,
            )

    def test_completion_intervals(self):
        for row in self.strategies:
            lower = row["completion_wilson_lower"]
            upper = row["completion_wilson_upper"]
            rate = row["completion_rate"]

            self.assertGreaterEqual(lower, 0)
            self.assertLessEqual(upper, 1)
            self.assertLessEqual(lower, rate)
            self.assertGreaterEqual(upper, rate)

    def test_cost_observation_counts(self):
        for row in self.strategies:
            self.assertEqual(
                row["cost_observations"],
                row["completed_orders"],
            )

    def test_missing_costs_without_completion(self):
        for row in self.strategies:
            if row["completed_orders"] == 0:
                for field in (
                    "mean_cost_dollars",
                    "median_cost_dollars",
                    "mean_cost_bps",
                    "median_cost_bps",
                ):
                    self.assertIsNone(row[field])

    def test_completed_cost_means(self):
        for row in self.strategies:
            rate = row["arrival_rate"]
            duration = row["execution_seconds"]
            strategy = row["strategy"]

            experiments = self.groups[(rate, duration)]

            completed = [
                experiment[strategy]
                for experiment in experiments.values()
                if experiment[strategy]["fully_executed"] == "1"
            ]

            if not completed:
                continue

            for unit in ("dollars", "bps"):
                expected = statistics.mean(
                    float(item[f"execution_cost_{unit}"])
                    for item in completed
                )

                self.assertAlmostEqual(
                    row[f"mean_cost_{unit}"],
                    expected,
                )

    def test_immediate_duration_invariance(self):
        for rate in analysis.ARRIVAL_RATES:
            rows = [
                row for row in self.strategies
                if row["strategy"] == "Immediate"
                and row["arrival_rate"] == rate
            ]

            self.assertEqual(len(rows), 5)

            for field in (
                "completion_rate",
                "mean_fill_rate",
                "mean_executed_quantity",
                "mean_cost_bps",
            ):
                self.assertEqual(
                    len({row[field] for row in rows}),
                    1,
                )

    def test_twap_completion_matrix(self):
        expected = {
            10: [0, 0, 0, 51, 100],
            25: [32, 82, 100, 100, 100],
            50: [100] * 5,
            100: [100] * 5,
            200: [100] * 5,
        }

        for rate, counts in expected.items():
            rows = sorted(
                (
                    row for row in self.configurations
                    if row["arrival_rate"] == rate
                ),
                key=lambda row: row["execution_seconds"],
            )

            self.assertEqual(
                [
                    row["twap_completed_orders"]
                    for row in rows
                ],
                counts,
            )

    def test_pov_completion_matrix(self):
        for row in self.configurations:
            expected = (
                100 if row["expected_events"] >= 12000
                else 0
            )

            self.assertEqual(
                row["pov_completed_orders"],
                expected,
            )

    def test_completed_triples(self):
        self.assertEqual(
            sum(
                row["fully_completed_triples"]
                for row in self.configurations
            ),
            600,
        )

    def test_comparable_pair_counts(self):
        counts = Counter(
            (row["baseline"], row["alternative"])
            for row in self.pairs
        )

        self.assertEqual(
            counts,
            {
                ("Immediate", "TWAP"): 1500,
                ("Immediate", "POV"): 600,
                ("TWAP", "POV"): 600,
            },
        )

    def test_unique_paired_observations(self):
        keys = {
            (
                row["arrival_rate"],
                row["execution_seconds"],
                row["seed"],
                row["baseline"],
                row["alternative"],
            )
            for row in self.pairs
        }

        self.assertEqual(len(keys), len(self.pairs))

    def test_pair_completion_eligibility(self):
        for row in self.pairs:
            key = (
                row["arrival_rate"],
                row["execution_seconds"],
            )

            experiment = self.groups[key][int(row["seed"])]

            for strategy in (
                row["baseline"],
                row["alternative"],
            ):
                self.assertEqual(
                    experiment[strategy]["fully_executed"],
                    "1",
                )

    def test_paired_dollar_savings(self):
        for row in self.pairs:
            self.assertAlmostEqual(
                row["savings_dollars"],
                row["baseline_cost_dollars"]
                - row["alternative_cost_dollars"],
            )

    def test_paired_bps_savings(self):
        for row in self.pairs:
            key = (
                row["arrival_rate"],
                row["execution_seconds"],
            )

            experiment = self.groups[key][int(row["seed"])]

            baseline = experiment[row["baseline"]]
            alternative = experiment[row["alternative"]]

            expected = (
                float(baseline["execution_cost_bps"])
                - float(alternative["execution_cost_bps"])
            )

            self.assertAlmostEqual(
                row["savings_bps"],
                expected,
            )

    def test_pairwise_accounting(self):
        for row in self.comparisons:
            self.assertEqual(
                row["comparable_pairs"]
                + row["excluded_pairs"],
                100,
            )

            self.assertEqual(
                row["baseline_wins"]
                + row["alternative_wins"]
                + row["ties"],
                row["comparable_pairs"],
            )

    def test_sign_test_pvalues(self):
        for row in self.comparisons:
            wins = row["alternative_wins"]
            losses = row["baseline_wins"]

            if wins + losses == 0:
                self.assertIsNone(
                    row["sign_test_pvalue"]
                )

                continue

            expected = binomtest(
                wins,
                wins + losses,
                p=0.5,
                alternative="two-sided",
            ).pvalue

            self.assertAlmostEqual(
                row["sign_test_pvalue"],
                expected,
                delta=expected * 1e-10,
            )

    def test_empty_comparisons(self):
        for row in self.comparisons:
            if row["comparable_pairs"] == 0:
                for field in (
                    "mean_savings_dollars",
                    "mean_savings_bps",
                    "alternative_win_rate",
                    "student_95_lower",
                    "student_95_upper",
                    "bootstrap_95_lower",
                    "bootstrap_95_upper",
                ):
                    self.assertIsNone(row[field])

    def test_observed_strategy_wins(self):
        wins = Counter()

        for row in self.comparisons:
            key = (
                row["baseline"],
                row["alternative"],
            )

            wins[key] += row["alternative_wins"]

        self.assertEqual(
            wins,
            {
                ("Immediate", "TWAP"): 1500,
                ("Immediate", "POV"): 590,
                ("TWAP", "POV"): 3,
            },
        )

    def test_pov_required_volume(self):
        for row in self.diagnostics:
            self.assertEqual(
                row["required_external_volume"],
                100000,
            )

    def test_pov_integer_capacity(self):
        for row in self.diagnostics:
            volume = row["external_traded_volume"]

            expected = min(
                10000,
                volume // 10,
            )

            self.assertEqual(
                row["executable_capacity"],
                expected,
            )

            self.assertEqual(
                row["executed_quantity"],
                expected,
            )

    def test_pov_capacity_reached(self):
        for row in self.diagnostics:
            self.assertEqual(row["capacity_gap"], 0)
            self.assertEqual(row["capacity_reached"], 1)

    def test_pov_volume_classification(self):
        for row in self.diagnostics:
            expected = int(
                row["external_traded_volume"] >= 100000
            )

            self.assertEqual(
                row["predicted_completion"],
                expected,
            )

            self.assertEqual(
                row["observed_completion"],
                expected,
            )

            self.assertEqual(
                row["classification_mismatch"],
                0,
            )

    def test_reject_missing_strategy_summary(self):
        results = deepcopy(self.results)
        results["strategy_summary"].pop()

        with self.assertRaisesRegex(
            ValueError,
            "strategy_summary",
        ):
            analysis.validate_analysis(results)

    def test_reject_missing_paired_observation(self):
        results = deepcopy(self.results)
        results["paired_observations"].pop()

        with self.assertRaisesRegex(
            ValueError,
            "Paired observation count mismatch",
        ):
            analysis.validate_analysis(results)

    def test_reject_invalid_pair_accounting(self):
        results = deepcopy(self.results)
        results["pairwise_summary"][0]["excluded_pairs"] += 1

        with self.assertRaisesRegex(
            ValueError,
            "Invalid pair accounting",
        ):
            analysis.validate_analysis(results)

    def test_reject_invalid_win_accounting(self):
        results = deepcopy(self.results)
        results["pairwise_summary"][0]["baseline_wins"] += 1

        with self.assertRaisesRegex(
            ValueError,
            "Invalid win accounting",
        ):
            analysis.validate_analysis(results)

    def test_reject_invalid_fill_rate(self):
        results = deepcopy(self.results)
        results["strategy_summary"][0]["mean_fill_rate"] = 1.1

        with self.assertRaisesRegex(
            ValueError,
            "Invalid mean fill rate",
        ):
            analysis.validate_analysis(results)

    def test_reject_invalid_completion_rate(self):
        results = deepcopy(self.results)
        results["strategy_summary"][0]["completion_rate"] = -0.1

        with self.assertRaisesRegex(
            ValueError,
            "Invalid completion rate",
        ):
            analysis.validate_analysis(results)

    def test_reject_invalid_cost_count(self):
        results = deepcopy(self.results)
        results["strategy_summary"][0]["cost_observations"] += 1

        with self.assertRaisesRegex(
            ValueError,
            "Invalid cost observation count",
        ):
            analysis.validate_analysis(results)

    def test_reject_cost_without_completion(self):
        results = deepcopy(self.results)

        row = next(
            row for row in results["strategy_summary"]
            if row["completed_orders"] == 0
        )

        row["mean_cost_bps"] = 1.0

        with self.assertRaisesRegex(
            ValueError,
            "Cost reported for zero completed orders",
        ):
            analysis.validate_analysis(results)

    def test_reject_negative_capacity_gap(self):
        results = deepcopy(self.results)

        results["configuration_summary"][0][
            "pov_mean_capacity_gap"
        ] = -1

        with self.assertRaisesRegex(
            ValueError,
            "Negative mean POV capacity gap",
        ):
            analysis.validate_analysis(results)

    def test_csv_export(self):
        with TemporaryDirectory() as temporary:
            directory = Path(temporary)

            with patch.object(
                analysis,
                "OUTPUT_DIRECTORY",
                directory,
            ):
                with contextlib.redirect_stdout(io.StringIO()):
                    analysis.export_analysis(self.results)

            for name, rows in self.results.items():
                path = directory / f"{name}.csv"

                self.assertTrue(path.is_file())

                with path.open(
                    encoding="utf-8",
                    newline="",
                ) as file:
                    exported = list(csv.DictReader(file))

                self.assertEqual(
                    len(exported),
                    len(rows),
                )

                self.assertEqual(
                    list(exported[0]),
                    list(rows[0]),
                )


if __name__ == "__main__":
    unittest.main()