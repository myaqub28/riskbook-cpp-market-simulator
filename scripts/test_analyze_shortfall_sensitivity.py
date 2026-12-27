import unittest
from itertools import product

import analyze_shortfall_sensitivity as a


def point(cost, fill=1):
    return fill == 1, fill, None if cost is None else (cost-1, 1, cost)


class SensitivityTests(unittest.TestCase):
    def test_grid(self):
        grid = list(product([10000], range(5), range(5), [1000]))
        rows = list(a.contrasts(grid))
        self.assertEqual(len(rows), 56)
        self.assertEqual(sum(len(c) == 4 for _, c, _ in rows), 16)

    def test_gap(self):
        with self.assertRaises(ValueError):
            list(a.contrasts([(1, 1, 1, 1), (1, 2, 2, 1)]))

    def test_baseline(self):
        self.assertEqual(list(a.contrasts([(1, 2, 3, 4)])), [])

    def test_seed_alignment(self):
        with self.assertRaises(ValueError):
            a.comparison([{1: point(1)}, {2: point(1)}], [-1, 1])

    def test_missing(self):
        result = a.comparison([{1: point(1), 2: point(None, 0.5)},
                               {2: point(20), 1: point(4)}], [-1, 1])
        self.assertEqual(result["matched"], 1)
        self.assertEqual(result["shortfall_change_bps_mean"], 3)
        self.assertEqual(result["completion_change_pp"], 50)
        self.assertEqual(result["fill_change_pp"], 25)

    def test_interaction(self):
        result = a.comparison([{1: point(v)} for v in (1, 3, 4, 9)], [1, -1, -1, 1])
        self.assertEqual(result["shortfall_change_bps_mean"], 3)

    def test_common_rank(self):
        samples = {s: {1: point(v), 2: point(w)} for s, v, w in
                   zip(a.STRATEGIES, (3, 1, 1), (-99, None, 4))}
        rows = list(a.rankings(samples))
        self.assertEqual([r["rank"] for r in rows], [3, 1, 1])
        self.assertTrue(all(r["common_count"] == 1 for r in rows))

    def test_unavailable(self):
        rows = list(a.rankings({s: {1: point(None)} for s in a.STRATEGIES}))
        self.assertTrue(all(r["rank"] is None for r in rows))
