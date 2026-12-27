import unittest

from analyze_shortfall_selection import REPETITIONS, bootstrap, summarize
from test_analyze_shortfall_pairs import order, sample


class SelectionTests(unittest.TestCase):
    def run_pair(self, *rows):
        return summarize(sample(*rows), "TWAP", "POV")

    def test_mixed(self):
        r = self.run_pair((order(1), order(2)), (order(6), order(1, 50, 2)))
        self.assertEqual(r["shift_shortfall_bps"], 2)
        self.assertAlmostEqual(r["shift_execution_bps"], 3)
        self.assertEqual(r["shift_opportunity_bps"], -1)
        self.assertEqual(r["ranking_reversal"], 1)
        self.assertIsNone(r["shift_p025_bps"])

    def test_no_completions(self):
        r = self.run_pair((order(1, 50), order(2)))
        self.assertIsNone(r["shift_shortfall_bps"])
        self.assertIsNone(r["ranking_reversal"])
        self.assertEqual(r["incomplete_shortfall_bps"], -1)

    def test_full(self):
        r = self.run_pair((order(1), order(2)))
        self.assertEqual(r["shift_shortfall_bps"], 0)
        self.assertIsNone(r["incomplete_shortfall_bps"])

    def test_missing(self):
        r = self.run_pair((order(None, 10), order(1)), (order(1), order(1)))
        self.assertEqual(r["coverage"], 0.5)
        self.assertEqual(r["incomplete_available"], 0)

    def test_unavailable(self):
        r = self.run_pair((order(None, 50), order(1)))
        self.assertEqual(r["status"], "unavailable")
        self.assertIsNone(r["available_shortfall_bps"])

    def test_joint_resampling(self):
        args = ([1, 1, 5, 5], [True, True, False, False])
        used, skipped, low, high = bootstrap(*args)
        self.assertEqual(used + skipped, REPETITIONS)
        self.assertGreater(skipped, 0)
        self.assertEqual((low, high), (0, 3))
        self.assertEqual(bootstrap(*args), (used, skipped, low, high))

    def test_unequal_weights(self):
        r = self.run_pair((order(2), order(1)), (order(3), order(2)),
                          (order(5), order(1, 20)))
        self.assertEqual(r["shift_shortfall_bps"], 1)
