import unittest

from analyze_shortfall_benchmarks import NAMES, summarize, values


def sample():
    return {s: dict(side="Buy", arrival_midpoint="100", terminal_midpoint=str(m),
                    parent_quantity="100", executed_quantity="50", unfilled_quantity="50",
                    execution_cost_dollars="1", opportunity_cost_bps=str(o),
                    implementation_shortfall_bps=str(1+o))
            for s, m, o in zip(NAMES, (99, 100, 101), (-50, 0, 50))}


class BenchmarkTests(unittest.TestCase):
    def test_shared_mark(self):
        rows = list(summarize({1: sample()}))
        self.assertEqual([r["shared_median_rank"] for r in rows], [1, 1, 1])
        self.assertEqual([r["reported_rank"] for r in rows], [1, 2, 3])
        self.assertEqual(rows[0]["different_marks"], 1)

    def test_sell(self):
        r = sample()["TWAP"]
        r["side"] = "Sell"
        self.assertAlmostEqual(values(r, 101)[1], -49)

    def test_stress(self):
        self.assertAlmostEqual(values(sample()["TWAP"], 100)[3], 3.5)

    def test_full(self):
        r = sample()["TWAP"]
        r.update(executed_quantity="100", unfilled_quantity="0")
        self.assertEqual(values(r, 90), (1, 1, 1, 1))

    def test_exclusion(self):
        rows = sample()
        rows["TWAP"].update(terminal_midpoint="", opportunity_cost_bps="",
                            implementation_shortfall_bps="")
        results = list(summarize({1: rows}))
        self.assertEqual(results[1]["opportunity_missing"], 1)
        self.assertTrue(all(r["reported_rank"] is None for r in results))

    def test_unmatched(self):
        rows = sample()
        rows["TWAP"]["side"] = "Sell"
        with self.assertRaises(ValueError):
            list(summarize({1: rows}))

    def test_signs(self):
        rows = list(summarize({1: sample()}))
        for r, sign in zip(rows, ("negative", "zero", "positive")):
            self.assertEqual(r["opportunity_"+sign], 1)
