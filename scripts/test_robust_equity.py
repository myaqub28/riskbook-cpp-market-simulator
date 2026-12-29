import unittest

import numpy as np

import robust_equity as study


class RobustEquityTests(unittest.TestCase):
    def test_empty(self):
        result = study.estimate(np.array([]))
        self.assertEqual(result["pairs"], 0)
        self.assertIsNone(result["mean_usd"])

    def test_single(self):
        result = study.estimate(np.array([3.0]))
        self.assertEqual(result["mean_usd"], 3)
        self.assertIsNone(result["bootstrap_low"])

    def test_constant_difference(self):
        result = study.estimate(np.full(100, -4.0))
        for field in ("t_low", "t_high", "bootstrap_low", "bootstrap_high"):
            self.assertEqual(result[field], -4)

    def test_leave_one_out(self):
        result = study.estimate(np.array([1., 3., 8.]))
        self.assertEqual(result["loo_min"], 2)
        self.assertEqual(result["loo_max"], 5.5)
        self.assertEqual(result["median_usd"], 3)

    def test_reproducibility(self):
        x = np.arange(20, dtype=float)
        self.assertEqual(study.estimate(x), study.estimate(x))

    def test_two_point_bootstrap(self):
        result = study.estimate(np.array([-2., 4.]))
        self.assertEqual(result["bootstrap_low"], -2)
        self.assertEqual(result["bootstrap_high"], 4)

    def test_filters_are_independent(self):
        data = {}
        for seed in range(1, 101):
            data["buy", 100, "Immediate", seed] = (seed, seed != 1, seed == 2)
            data["buy", 100, "TWAP", seed] = (1, True, False)
        args = data, "buy", 100, "Immediate", "TWAP"
        self.assertEqual(len(study.differences(*args, "all")), 100)
        self.assertEqual(study.differences(*args, "jointly_completed")[0], 1)
        self.assertEqual(study.differences(*args, "gap_free")[0], 0)
