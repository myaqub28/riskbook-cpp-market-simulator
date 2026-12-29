import unittest

from compare_equity_sides import PRIMARY, compare, holm


class EquitySideTests(unittest.TestCase):
    def test_holm_restores_order_and_enforces_monotonicity(self):
        self.assertEqual(holm([0.04, 0.01, 0.03]), [0.06, 0.03, 0.06])

    def test_holm_caps_and_rejects_invalid_values(self):
        self.assertEqual(holm([0.9, 0.9]), [1, 1])
        with self.assertRaises(ValueError):
            holm([float("nan")])

    def test_common_means_and_direction(self):
        row = compare({2: 3, 1: 5, 3: 90}, {1: 2, 2: 2, 3: None}, PRIMARY)
        self.assertEqual(row["pairs"], 2)
        self.assertEqual(row["buy_mean"], 4)
        self.assertEqual(row["sell_mean"], 2)
        self.assertEqual(row["buy_minus_sell"], 2)
        self.assertAlmostEqual(row["p_two_sided"], 0.2951672353)

    def test_no_joint_recoveries(self):
        row = compare({1: None}, {1: 3}, "longest_completed_seconds")
        self.assertEqual(row["pairs"], 0)
        self.assertIsNone(row["sell_mean"])
        self.assertIsNone(row["buy_minus_sell"])

    def test_binary_rate_is_descriptive(self):
        row = compare({1: 100, 2: 0}, {1: 0, 2: 0}, "completion_pct")
        self.assertEqual(row["buy_minus_sell"], 50)
        self.assertIsNone(row["ci95_low"])
        self.assertIsNone(row["p_two_sided"])

    def test_constant_difference_has_no_t_test(self):
        row = compare({1: 3, 2: 4}, {1: 2, 2: 3}, PRIMARY)
        self.assertIsNone(row["p_two_sided"])

    def test_mismatched_seeds(self):
        with self.assertRaises(ValueError):
            compare({1: 4}, {2: 4}, PRIMARY)
