import tempfile
import unittest
from pathlib import Path

import run_equity_sizes as study


class EquitySizeTests(unittest.TestCase):
    def setUp(self):
        self.rows = [
            dict(side="buy", shares="100", intervals="120", seeds="100", n="100",
                 first=name, second="", mean="1", metric=metric)
            for name in study.STRATEGIES for metric in study.METRICS
        ]
        self.rows.extend(dict(self.rows[0], metric=str(i)) for i in range(45))

    def collect(self):
        return list(study.collect(self.rows, "buy", 100, 100))

    def test_preserves_missing_pnl(self):
        self.rows[4].update(n="0", mean="")
        result = self.collect()
        self.assertEqual(len(result), 3)
        self.assertEqual(result[0]["terminal_pnl_n"], "0")
        self.assertEqual(result[0]["terminal_pnl_usd"], "")

    def test_duplicate_estimate(self):
        self.rows[-1] = self.rows[0]
        with self.assertRaisesRegex(ValueError, "Repeated"):
            self.collect()

    def test_wrong_size(self):
        self.rows[0]["shares"] = "250"
        with self.assertRaisesRegex(ValueError, "configuration"):
            self.collect()

    def test_missing_drawdown(self):
        self.rows[0]["n"] = "99"
        with self.assertRaisesRegex(ValueError, "Incomplete"):
            self.collect()

    def test_preserves_existing_directory(self):
        with tempfile.TemporaryDirectory() as root:
            with self.assertRaises(FileExistsError):
                study.run(Path(__file__), Path(root), "buy", 100)
