"""Small hand-calculated fixture for the single-side export validator."""

import csv
import tempfile
import unittest
from decimal import Decimal as D
from pathlib import Path

import validate_equity as v


class EquityValidationTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.samples = []
        self.summaries = []
        for name in v.STRATEGIES:
            # A purchase at 100 cents, followed by a gap and an observed recovery.
            for i, mark in enumerate((None, 100, 90, None, 100, 80)):
                filled = i >= 2 or (i == 1 and name != "POV")
                pos = 12 if filled else 0
                cash = v.CAPITAL - pos * 100
                market = 0 if not pos else None if mark is None else pos * mark
                equity = None if market is None else cash + market
                pnl = None if equity is None else equity - v.CAPITAL
                loss = None if pnl is None else -pnl
                balances = [cash, pos, 100 if pos else None, mark, market, equity, 0, pnl, pnl]
                self.samples.append([1, name, i, (0, 60, 90, 120, 150, 180)[i], *balances,
                                     (0, 60, 60, 60, 150, 150)[i], v.CAPITAL, loss,
                                     None if loss is None else D(loss) / v.CAPITAL])
            self.summaries.append([1, name, "buy", v.CAPITAL, 12, 12, 0, 1, 0, 0,
                                   6, 5, 1, D(5)/6, 180, *balances, 240, 150, 180,
                                   D(240)/v.CAPITAL, 150, 180, 1, 1, 90, 30, 0])

    def validate(self):
        for filename, header, rows in (("risk.csv", v.RISK, self.summaries),
                                        ("equity.csv", v.HISTORY, self.samples)):
            with (self.root / filename).open("w", newline="", encoding="utf-8") as stream:
                csv.writer(stream).writerows([header, *rows])
        v.validate(self.root, 1, 4, "buy", 12)

    def test_valid_gap_recovery_and_open_decline(self):
        self.validate()

    def test_invalid_history(self):
        for field, index, bad in (("mark_cents", 2, "NaN"), ("position", 2, -12),
                                  ("equity_cents", 3, 0), ("cash_cents", 2, 42),
                                  ("peak_seconds", 4, 60), ("drawdown_cents", 2, 119),
                                  ("unrealized_pnl_cents", 2, 1), ("time_seconds", 1, 61)):
            with self.subTest(field=field):
                col = v.HISTORY.index(field)
                original = self.samples[index][col]
                self.samples[index][col] = bad
                with self.assertRaises(ValueError):
                    self.validate()
                self.samples[index][col] = original

    def test_invalid_summary(self):
        for field in ("coverage", "max_drawdown_fraction", "cash_trough_seconds",
                      "completed_with_gaps", "longest_completed_seconds", "open_age_seconds",
                      "open_has_gaps", "implementation_shortfall_bps", "execution_cost_bps",
                      "unfilled", "total_pnl_cents"):
            with self.subTest(field=field):
                col = v.RISK.index(field)
                self.summaries[0][col] += 1
                with self.assertRaises(ValueError):
                    self.validate()
                self.summaries[0][col] -= 1

    def test_truncated_history(self):
        self.samples.pop()
        with self.assertRaises(ValueError):
            self.validate()

    def test_extra_summary(self):
        self.summaries.append(self.summaries[0])
        with self.assertRaises(ValueError):
            self.validate()

    def test_mixed_seeds(self):
        self.samples[8][0] = 2
        with self.assertRaises(ValueError):
            self.validate()


if __name__ == "__main__":
    unittest.main()
