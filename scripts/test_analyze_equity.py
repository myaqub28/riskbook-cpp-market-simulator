import unittest
from decimal import Decimal

import analyze_equity as analysis


class EquityAnalysisTests(unittest.TestCase):
    def test_seed_alignment_and_difference_sign(self):
        self.assertEqual(analysis.matched({2: 4, 1: 3}, {1: 7, 2: 2}), [-4, 2])

    def test_only_common_measurable_seeds(self):
        first = {1: None, 2: 0, 3: 1}
        second = {1: 3, 2: 4, 3: None}
        self.assertEqual(analysis.matched(first, second), [-4])

    def test_mismatched_seeds_rejected(self):
        with self.assertRaises(ValueError):
            analysis.matched({1: 0}, {2: 0})

    def test_sparse_intervals(self):
        self.assertEqual(analysis.estimate([]), (None, None, None))
        self.assertEqual(analysis.estimate([2]), (2, None, None))

    def test_known_student_interval(self):
        mean, low, high = analysis.estimate([1, 2, 3])
        self.assertEqual(mean, 2)
        self.assertAlmostEqual(low, -0.4841377117)
        self.assertAlmostEqual(high, 4.4841377117)

    def test_units_and_missing_recovery(self):
        result = analysis.metrics(dict(
            max_drawdown_cents=Decimal("123.5"), max_drawdown_fraction=Decimal("0.0002"),
            total_pnl_cents=None, fill_rate=Decimal("0.25"), unfilled=3, coverage=1,
            completed_episodes=0, open_age_seconds=0, longest_completed_seconds=None))
        self.assertEqual(result["max_drawdown_usd"], 1.235)
        self.assertEqual(result["max_drawdown_bps"], 2)
        self.assertEqual(result["fill_pct"], 25)
        self.assertEqual(result["open_at_last_mark_pct"], 100)
        self.assertIsNone(result["terminal_pnl_usd"])
        self.assertIsNone(result["longest_completed_seconds"])
