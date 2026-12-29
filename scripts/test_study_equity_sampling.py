import unittest
from decimal import Decimal

from study_equity_sampling import aligned, compare
from validate_equity import BALANCES


class SamplingTests(unittest.TestCase):
    def setUp(self):
        self.fine = [dict.fromkeys(BALANCES, "0") | dict(
            seed="1", strategy="TWAP", sample_index=i, time_seconds=t)
            for i, t in enumerate((0, 60, 60.25, 60.5))]
        self.coarse = [self.fine[0], self.fine[1], dict(self.fine[3], sample_index=2)]

    def test_opening_and_execution_grid(self):
        aligned(self.fine, self.coarse, 240)

    def test_corrupt_balance(self):
        self.coarse[-1]["cash_cents"] = "1"
        with self.assertRaises(ValueError):
            aligned(self.fine, self.coarse, 240)

    def test_truncated_path(self):
        with self.assertRaises(ValueError):
            aligned(self.fine, self.coarse[:-1], 240)

    def test_seed_alignment_and_units(self):
        result = compare({1: Decimal("300"), 2: Decimal("400")},
                         {2: Decimal("400"), 1: Decimal("100")})
        self.assertEqual(result["mean_gap_usd"], 1)
        self.assertEqual(result["smaller_count"], 1)
        self.assertEqual(result["largest_gap_usd"], 2)

    def test_invalid_subset(self):
        with self.assertRaises(ValueError):
            compare({1: 100}, {1: 101})

    def test_different_seeds(self):
        with self.assertRaises(ValueError):
            compare({1: 100}, {2: 100})
