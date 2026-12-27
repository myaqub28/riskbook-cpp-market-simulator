"""Synthetic matched-seed regression cases."""
import unittest

import analyze_shortfall_pairs as pairs


def order(cost, residual=0, opportunity=0):
    return dict(parent_quantity="100", arrival_midpoint="100",
                executed_quantity=str(100 - residual), unfilled_quantity=str(residual),
                execution_cost_dollars=str(cost), opportunity_cost_bps=str(opportunity),
                implementation_shortfall_bps="" if cost is None else str(cost + opportunity))


def sample(*rows):
    return {i: {"TWAP": x, "POV": y} for i, (x, y) in enumerate(rows, 1)}


class PairTests(unittest.TestCase):
    def setUp(self):
        self.data = sample((order(1), order(2)), (order(6), order(1, 50, 2)))
        self.r = pairs.summarize(self.data, "TWAP", "POV")

    def test_sign_change(self):
        self.assertEqual(self.r["completed_bps_mean"], -1)
        self.assertEqual(self.r["shortfall_bps_mean"], 1)
        self.assertEqual(self.r["ranking_reversal"], 1)

    def test_components(self):
        self.assertAlmostEqual(self.r["execution_bps_mean"], 2)
        self.assertEqual(self.r["opportunity_bps_mean"], -1)

    def test_direction(self):
        other = pairs.summarize(self.data, "POV", "TWAP")
        self.assertEqual(other["shortfall_bps_mean"], -1)

    def test_bootstrap(self):
        self.assertEqual(pairs.bootstrap([-1, 3]), (-1, 3))
        self.assertEqual(pairs.bootstrap([3]), (None, None))

    def test_seed_order(self):
        reverse = dict(reversed(list(self.data.items())))
        self.assertEqual(self.r, pairs.summarize(reverse, "TWAP", "POV"))

    def test_missing(self):
        missing = order(None, 50)
        data = sample((missing, missing), (missing, order(3)), (order(1), order(2)))
        r = pairs.summarize(data, "TWAP", "POV")
        self.assertEqual(r["missing"], 2)
        self.assertEqual(r["both_missing"], 1)
        self.assertEqual(r["first_win_probability"], 1)

    def test_no_data(self):
        r = pairs.summarize(sample((order(None, 50), order(1))), "TWAP", "POV")
        for key in ("first_win_probability", "ranking_reversal", "shortfall_bps_mean"):
            self.assertIsNone(r[key])

    def test_ties(self):
        data = sample((order(1), order(1 + 1e-12)), (order(2), order(1)))
        r = pairs.summarize(data, "TWAP", "POV")
        self.assertEqual(r["tie_count"], 1)
        self.assertEqual(r["second_win_probability"], 0.5)

    def test_invalid_accounting(self):
        self.data[1]["TWAP"]["implementation_shortfall_bps"] = "9"
        with self.assertRaises(ValueError):
            pairs.summarize(self.data, "TWAP", "POV")
