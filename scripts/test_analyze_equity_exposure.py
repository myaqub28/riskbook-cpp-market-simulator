import unittest

from analyze_equity_exposure import inventory, paired


def path(at, quantity):
    return [{"position": 0}] + [
        {"time_seconds": 60 + i, "position": quantity if i >= at else 0}
        for i in range(121)
    ]


class ExposureTests(unittest.TestCase):
    def test_immediate_excludes_warmup(self):
        self.assertEqual(inventory(path(0, 100), 100), 12000)

    def test_terminal_fill_has_zero_holding_time(self):
        self.assertEqual(inventory(path(120, 100), 100), 0)

    def test_short_position_is_absolute(self):
        self.assertEqual(inventory(path(30, -40), 100), 3600)

    def test_off_schedule_fill_rejected(self):
        with self.assertRaises(ValueError):
            inventory(path(11, 10), 100)

    def test_wrong_timestamp_rejected(self):
        rows = path(0, 10)
        rows[10]["time_seconds"] = 70
        with self.assertRaises(ValueError):
            inventory(rows, 100)

    def test_matched_completion_and_sign(self):
        a = {2: dict(complete=0, max_drawdown_usd=10), 1: dict(complete=1, max_drawdown_usd=2)}
        b = {1: dict(complete=1, max_drawdown_usd=4), 2: dict(complete=1, max_drawdown_usd=6)}
        self.assertEqual(paired(a, b, False)["mean_difference_usd"], 1)
        restricted = paired(a, b, True)
        self.assertEqual(restricted["mean_difference_usd"], -2)
        self.assertIsNone(restricted["ci95_low"])

    def test_no_completed_pairs(self):
        a = {1: dict(complete=0, max_drawdown_usd=10)}
        result = paired(a, a, True)
        self.assertEqual(result["pairs"], 0)
        self.assertIsNone(result["mean_difference_usd"])

    def test_different_seed_sets_rejected(self):
        with self.assertRaises(ValueError):
            paired({1: {}}, {2: {}}, False)
