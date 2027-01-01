"""Regression tests for matched pre-trade risk statistics."""

import csv
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

import numpy as np

import analyze_risk as risk


def row(seed, strategy, cost):
    return dict(study="cash", setting="base", seed=str(seed), strategy=strategy,
                outcome="completed", fill_rate="1", executed_quantity="100",
                remaining_quantity="0", executed_notional_cents="12345",
                execution_cost_bps=cost, opportunity_cost_bps="0",
                shortfall_bps=cost, total_pnl_cents="-125")


class RiskAnalysisTests(unittest.TestCase):
    def test_units(self):
        values = risk.measure(row(1, "Immediate", "2"))
        np.testing.assert_allclose(values, [100, 100, 0, 0, 0, 0, 123.45, 2, 0, 2, -1.25])

    def test_partial_child_rejection(self):
        data = row(1, "TWAP", "2")
        data.update(outcome="child_rejected", fill_rate="0.4",
                    executed_quantity="40", remaining_quantity="60")
        self.assertEqual(risk.measure(data)[:6], (40, 0, 0, 100, 0, 100))

    def test_parent_rejection(self):
        data = row(1, "POV", "")
        data.update(outcome="parent_rejected", fill_rate="0", executed_quantity="0",
                    remaining_quantity="100", executed_notional_cents="0",
                    opportunity_cost_bps="", total_pnl_cents="")
        values = risk.measure(data)
        self.assertEqual(values[:7], (0, 0, 100, 0, 100, 0, 0))
        self.assertTrue(np.isnan(values[7:]).all())

    def test_empty_and_singleton(self):
        self.assertEqual(risk.estimate(np.array([]), None, 100), (0, None, None, None, None, None))
        self.assertEqual(risk.estimate(np.array([3]), None, 100), (1, 3, None, None, None, None))

    def test_constant_difference(self):
        result = risk.estimate(np.array([4., 4.]), np.random.default_rng(1), 100)
        self.assertEqual(result, (2, 4, 4, 4, 4, 4))

    def test_intervals_and_repeatability(self):
        def run():
            return risk.estimate(np.array([1., 2., 3.]), np.random.default_rng(7), 5000)

        result = run()
        self.assertEqual(result, run())
        np.testing.assert_allclose(result, [3, 2, -0.48413771, 4.48413771, 1, 3], atol=1e-7)

    def test_matched_seeds_and_missing_values(self):
        rows = [row(1, "Immediate", "10"), row(2, "Immediate", ""),
                row(2, "TWAP", "99"), row(1, "TWAP", "3"),
                row(1, "POV", ""), row(2, "POV", "")]
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "fixture.csv"
            with path.open("w", newline="") as stream:
                writer = csv.DictWriter(stream, fieldnames=rows[0])
                writer.writeheader()
                writer.writerows(rows)
            with patch.object(risk, "validate"), patch.object(
                    risk, "design", return_value=[("cash", "base", {})]):
                output = list(risk.summarize(path, 7, 100))
        self.assertEqual(len(output), 66)
        costs = {(r[3], r[4]): r[5:] for r in output if r[2] == "execution_cost_bps"}
        self.assertEqual(costs["Immediate", "TWAP"][:2], (1, 7))
        self.assertEqual(costs["Immediate", "POV"][:2], (0, None))
        self.assertEqual(costs["TWAP", ""], (2, 51, None, None, None, None))

    def test_invalid_input(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "bad.csv"
            path.write_text("wrong,header\n", encoding="utf-8")
            with self.assertRaises(ValueError):
                list(risk.summarize(path, 7, 100))


if __name__ == "__main__":
    unittest.main()
