"""Regression tests for implementation shortfall statistics."""

import math
import tempfile
import unittest

from pathlib import Path

from scipy.stats import t

import analyze_strategy_shortfall as analysis


def make_row(
    seed=1,
    strategy="Immediate",
    requested=1000,
    executed=600,
    arrival=100.0,
    execution_cost=30.0,
    opportunity_bps=8.0,
    shortfall_bps=11.0,
):
    unfilled = requested - executed

    return {
        "seed": str(seed),
        "strategy": strategy,
        "side": "Buy",
        "parent_quantity": str(requested),
        "warmup_seconds": "60",
        "execution_seconds": "120",
        "arrival_rate": "100",
        "twap_slices": "12",
        "pov_observations": "12",
        "participation_bps": "1000",
        "executed_quantity": str(executed),
        "unfilled_quantity": str(unfilled),
        "fill_rate": str(executed / requested),
        "fully_executed": str(int(unfilled == 0)),
        "arrival_midpoint": str(arrival),
        "terminal_midpoint": "100.20",
        "execution_cost_dollars": str(execution_cost),
        "opportunity_cost_bps": str(opportunity_bps),
        "implementation_shortfall_bps": str(shortfall_bps),
        "implementation_shortfall_dollars": str(
            shortfall_bps * requested * arrival / 10000
        ),
    }


def make_experiments():
    return {
        seed: {
            strategy: make_row(
                seed=seed,
                strategy=strategy,
            )
            for strategy in analysis.STRATEGIES
        }
        for seed in range(1, 101)
    }


def make_summary():
    return analysis.summarize_strategy(
        "order_size",
        (1000, 120, 100, 1000),
        make_experiments(),
        "Immediate",
    )

class ShortfallDistributionTests(unittest.TestCase):

    def test_empty_distribution(self):
        result = analysis.summarize_distribution(
            [],
            "cost",
        )

        self.assertEqual(result["cost_count"], 0)
        self.assertIsNone(result["cost_mean"])
        self.assertIsNone(result["cost_median"])
        self.assertIsNone(result["cost_std"])
        self.assertIsNone(result["cost_student_95_lower"])
        self.assertIsNone(result["cost_student_95_upper"])

    def test_single_observation(self):
        result = analysis.summarize_distribution(
            [5.0],
            "cost",
        )

        self.assertEqual(result["cost_count"], 1)
        self.assertEqual(result["cost_mean"], 5.0)
        self.assertEqual(result["cost_median"], 5.0)
        self.assertIsNone(result["cost_std"])
        self.assertIsNone(result["cost_standard_error"])
        self.assertIsNone(result["cost_student_95_lower"])
        self.assertIsNone(result["cost_student_95_upper"])

    def test_arithmetic_mean(self):
        result = analysis.summarize_distribution(
            [1.0, 2.0, 3.0, 4.0, 5.0],
            "cost",
        )

        self.assertAlmostEqual(
            result["cost_mean"],
            3.0,
        )

    def test_median(self):
        result = analysis.summarize_distribution(
            [1.0, 2.0, 3.0, 100.0],
            "cost",
        )

        self.assertAlmostEqual(
            result["cost_median"],
            2.5,
        )

    def test_sample_standard_deviation(self):
        result = analysis.summarize_distribution(
            [1.0, 2.0, 3.0, 4.0, 5.0],
            "cost",
        )

        self.assertAlmostEqual(
            result["cost_std"],
            math.sqrt(2.5),
        )

    def test_standard_error(self):
        result = analysis.summarize_distribution(
            [1.0, 2.0, 3.0, 4.0, 5.0],
            "cost",
        )

        self.assertAlmostEqual(
            result["cost_standard_error"],
            math.sqrt(2.5 / 5),
        )

    def test_linear_percentiles(self):
        result = analysis.summarize_distribution(
            [0.0, 10.0, 20.0, 30.0, 40.0],
            "cost",
        )

        self.assertAlmostEqual(result["cost_p05"], 2.0)
        self.assertAlmostEqual(result["cost_p25"], 10.0)
        self.assertAlmostEqual(result["cost_p75"], 30.0)
        self.assertAlmostEqual(result["cost_p95"], 38.0)

    def test_student_confidence_interval(self):
        result = analysis.summarize_distribution(
            [1.0, 2.0, 3.0, 4.0, 5.0],
            "cost",
        )

        critical = t.ppf(0.975, df=4)

        margin = critical * math.sqrt(2.5 / 5)

        self.assertAlmostEqual(
            result["cost_student_95_lower"],
            3.0 - margin,
        )

        self.assertAlmostEqual(
            result["cost_student_95_upper"],
            3.0 + margin,
        )

    def test_constant_distribution(self):
        result = analysis.summarize_distribution(
            [7.0] * 100,
            "cost",
        )

        self.assertEqual(result["cost_std"], 0.0)

        self.assertAlmostEqual(
            result["cost_student_95_lower"],
            7.0,
        )

        self.assertAlmostEqual(
            result["cost_student_95_upper"],
            7.0,
        )

    def test_negative_observations(self):
        result = analysis.summarize_distribution(
            [-5.0, -2.0, 1.0],
            "cost",
        )

        self.assertAlmostEqual(result["cost_mean"], -2.0)
        self.assertEqual(result["cost_minimum"], -5.0)
        self.assertEqual(result["cost_maximum"], 1.0)

    def test_rejects_nonfinite_observations(self):
        for value in (
            float("nan"),
            float("inf"),
            float("-inf"),
        ):
            with self.subTest(value=value):
                with self.assertRaises(ValueError):
                    analysis.summarize_distribution(
                        [1.0, value],
                        "cost",
                    )

class ShortfallDecompositionTests(unittest.TestCase):

    def test_parent_notional_execution_contribution(self):
        row = make_row()

        result = analysis.calculate_execution_contribution(
            row
        )

        self.assertAlmostEqual(result, 3.0)

    def test_financial_components(self):
        row = make_row()

        execution, opportunity, shortfall = (
            analysis.financial_components(row)
        )

        self.assertAlmostEqual(execution, 3.0)
        self.assertAlmostEqual(opportunity, 8.0)
        self.assertAlmostEqual(shortfall, 11.0)

    def test_zero_execution_contribution(self):
        row = make_row(
            executed=0,
            execution_cost=0.0,
        )

        row["execution_cost_dollars"] = ""

        self.assertEqual(
            analysis.calculate_execution_contribution(row),
            0.0,
        )

    def test_missing_arrival_benchmark(self):
        row = make_row()

        row["arrival_midpoint"] = ""

        self.assertIsNone(
            analysis.calculate_execution_contribution(row)
        )

    def test_invalid_arrival_benchmark(self):
        row = make_row()

        row["arrival_midpoint"] = "0"

        with self.assertRaises(ValueError):
            analysis.calculate_execution_contribution(
                row
            )

    def test_missing_execution_cost(self):
        row = make_row()

        row["execution_cost_dollars"] = ""

        with self.assertRaises(ValueError):
            analysis.calculate_execution_contribution(
                row
            )

    def test_missing_shortfall_is_supported(self):
        row = make_row()

        row["implementation_shortfall_bps"] = ""

        self.assertIsNone(
            analysis.financial_components(row)
        )

    def test_missing_opportunity_cost_is_rejected(self):
        row = make_row()

        row["opportunity_cost_bps"] = ""

        with self.assertRaises(ValueError):
            analysis.financial_components(row)

    def test_incorrect_decomposition_is_rejected(self):
        row = make_row(
            shortfall_bps=99.0,
        )

        with self.assertRaisesRegex(
            ValueError,
            "decomposition",
        ):
            analysis.financial_components(row)

    def test_favorable_opportunity_cost(self):
        row = make_row(
            opportunity_bps=-8.0,
            shortfall_bps=-5.0,
        )

        execution, opportunity, shortfall = (
            analysis.financial_components(row)
        )

        self.assertAlmostEqual(execution, 3.0)
        self.assertAlmostEqual(opportunity, -8.0)
        self.assertAlmostEqual(shortfall, -5.0)

class ShortfallGroupingTests(unittest.TestCase):

    def setUp(self):
        self.rows = [
            row
            for experiment in make_experiments().values()
            for row in experiment.values()
        ]

    def test_complete_matched_configuration(self):
        groups = analysis.group_observations(
            self.rows
        )

        self.assertEqual(len(groups), 1)

        experiments = groups[
            (1000, 120, 100, 1000)
        ]

        self.assertEqual(len(experiments), 100)

        for records in experiments.values():
            self.assertEqual(
                set(records),
                set(analysis.STRATEGIES),
            )

    def test_duplicate_strategy_is_rejected(self):
        self.rows.append(
            self.rows[0].copy()
        )

        with self.assertRaisesRegex(
            ValueError,
            "Duplicate",
        ):
            analysis.group_observations(
                self.rows
            )

    def test_missing_strategy_is_rejected(self):
        self.rows.pop()

        with self.assertRaisesRegex(
            ValueError,
            "strategy coverage",
        ):
            analysis.group_observations(
                self.rows
            )

    def test_missing_seed_is_rejected(self):
        rows = [
            row for row in self.rows
            if row["seed"] != "100"
        ]

        with self.assertRaisesRegex(
            ValueError,
            "seed coverage",
        ):
            analysis.group_observations(rows)

    def test_unknown_strategy_is_rejected(self):
        self.rows[0]["strategy"] = "Unknown"

        with self.assertRaisesRegex(
            ValueError,
            "Unknown strategy",
        ):
            analysis.group_observations(
                self.rows
            )

    def test_expected_background_events(self):
        result = analysis.configuration_metadata(
            "market_activity",
            (10000, 120, 100, 1000),
        )

        self.assertEqual(
            result["expected_events"],
            12000,
        )

class ShortfallSummaryTests(unittest.TestCase):

    def test_summary_observation_count(self):
        result = make_summary()

        self.assertEqual(result["observations"], 100)
        self.assertEqual(result["partial_count"], 100)
        self.assertEqual(result["completed_count"], 0)

    def test_summary_availability(self):
        result = make_summary()

        self.assertEqual(
            result["available_shortfall_count"],
            100,
        )

        self.assertEqual(
            result["missing_shortfall_count"],
            0,
        )

        self.assertEqual(
            result["shortfall_coverage"],
            1.0,
        )

    def test_summary_financial_decomposition(self):
        result = make_summary()

        self.assertAlmostEqual(
            result["execution_contribution_bps_mean"],
            3.0,
        )

        self.assertAlmostEqual(
            result["opportunity_contribution_bps_mean"],
            8.0,
        )

        self.assertAlmostEqual(
            result["shortfall_bps_mean"],
            11.0,
        )

    def test_conditional_shortfall_distributions(self):
        result = make_summary()

        self.assertEqual(
            result["completed_shortfall_bps_count"],
            0,
        )

        self.assertIsNone(
            result["completed_shortfall_bps_mean"]
        )

        self.assertEqual(
            result["incomplete_shortfall_bps_count"],
            100,
        )

        self.assertAlmostEqual(
            result["incomplete_shortfall_bps_mean"],
            11.0,
        )

    def test_missing_shortfall_coverage(self):
        experiments = make_experiments()

        for seed in range(1, 11):
            row = experiments[seed]["Immediate"]

            row["terminal_midpoint"] = ""
            row["opportunity_cost_bps"] = ""
            row["implementation_shortfall_bps"] = ""
            row["implementation_shortfall_dollars"] = ""

        result = analysis.summarize_strategy(
            "order_size",
            (1000, 120, 100, 1000),
            experiments,
            "Immediate",
        )

        self.assertEqual(
            result["available_shortfall_count"],
            90,
        )

        self.assertEqual(
            result["missing_terminal_count"],
            10,
        )

        self.assertAlmostEqual(
            result["shortfall_coverage"],
            0.9,
        )

        self.assertAlmostEqual(
            result["shortfall_bps_mean"],
            11.0,
        )

    def test_fully_missing_distribution(self):
        experiments = make_experiments()

        for experiment in experiments.values():
            row = experiment["Immediate"]

            row["terminal_midpoint"] = ""
            row["opportunity_cost_bps"] = ""
            row["implementation_shortfall_bps"] = ""
            row["implementation_shortfall_dollars"] = ""

        result = analysis.summarize_strategy(
            "order_size",
            (1000, 120, 100, 1000),
            experiments,
            "Immediate",
        )

        self.assertEqual(
            result["available_shortfall_count"],
            0,
        )

        self.assertEqual(
            result["shortfall_coverage"],
            0.0,
        )

        self.assertIsNone(
            result["shortfall_bps_mean"]
        )

        analysis.validate_strategy_summary(
            result
        )

    def test_rejects_invalid_outcome_counts(self):
        result = make_summary()

        result["completed_count"] = 10

        with self.assertRaisesRegex(
            ValueError,
            "outcome counts",
        ):
            analysis.validate_strategy_summary(
                result
            )

    def test_rejects_invalid_financial_decomposition(self):
        result = make_summary()

        result["shortfall_bps_mean"] = 999.0

        with self.assertRaisesRegex(
            ValueError,
            "decomposition",
        ):
            analysis.validate_strategy_summary(
                result
            )

    def test_rejects_nonfinite_summary(self):
        result = make_summary()

        result["shortfall_bps_p95"] = float("inf")

        with self.assertRaisesRegex(
            ValueError,
            "Non-finite",
        ):
            analysis.validate_strategy_summary(
                result
            )

    def test_empty_summary_export_is_rejected(self):
        with tempfile.TemporaryDirectory() as directory:
            with self.assertRaises(ValueError):
                analysis.export_strategy_summary(
                    [],
                    Path(directory),
                )

    def test_strategy_summary_export(self):
        with tempfile.TemporaryDirectory() as directory:
            result = make_summary()

            path = analysis.export_strategy_summary(
                [result],
                Path(directory),
            )

            self.assertTrue(path.is_file())

            self.assertEqual(
                path.name,
                "strategy_summary.csv",
            )

            lines = path.read_text(
                encoding="utf-8"
            ).splitlines()

            self.assertEqual(len(lines), 2)


if __name__ == "__main__":
    unittest.main()