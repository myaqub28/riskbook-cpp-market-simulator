"""Regression checks for pre-trade risk research figures."""

import csv
import tempfile
import unittest
from itertools import combinations
from pathlib import Path

import plot_risk as risk


class RiskPlotTests(unittest.TestCase):
    def tearDown(self):
        risk.plt.close("all")

    def rates_data(self):
        data = {}
        for study, setting, _ in risk.design():
            for metric in risk.METRICS:
                for strategy in risk.STRATEGIES:
                    data[study, setting, metric, strategy, ""] = {
                        "mean": "50",
                        "n": "100",
                    }
        return data

    def paired_data(self):
        data = {}
        for a, b in combinations(risk.STRATEGIES, 2):
            data["child-quantity", "unrestricted", "shortfall_bps", a, b] = {
                "n": "100",
                "mean": "1.5",
                "t_ci95_low": "1.2",
                "t_ci95_high": "1.8",
                "bootstrap_ci95_low": "1.25",
                "bootstrap_ci95_high": "1.75",
            }
        return data

    def test_setting_labels(self):
        self.assertEqual(risk.label("unrestricted"), "Unrestricted")
        self.assertEqual(risk.label("shares-10000"), "10,000 shares")
        self.assertEqual(risk.label("long-9999"), "Long 9,999 shares")
        self.assertEqual(risk.label("usd-750000"), "$750,000")
        self.assertEqual(risk.label("gross-usd-1000000"), "Gross $1,000,000")

    def test_combined_controls(self):
        self.assertEqual(risk.label("q0-c0-g0"), "None enabled")
        self.assertEqual(risk.label("q1-c0-g0"), "Size")
        self.assertEqual(risk.label("q0-c1-g0"), "Cash")
        self.assertEqual(risk.label("q0-c0-g1"), "Gross")
        self.assertEqual(risk.label("q1-c1-g1"), "Size + Cash + Gross")

    def test_duplicate_summary(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "duplicate.csv"
            with path.open("w", newline="") as stream:
                writer = csv.writer(stream)
                writer.writerow(["study", "setting", "metric", "first", "second"])
                row = ["cash", "unrestricted", "fill_pct", "TWAP", ""]
                writer.writerow(row)
                writer.writerow(row)
            with self.assertRaises(ValueError):
                risk.read(path)

    def test_incomplete_summary(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "incomplete.csv"
            path.write_text(
                "study,setting,metric,first,second\n"
                "cash,unrestricted,fill_pct,TWAP,\n",
                encoding="utf-8",
            )
            with self.assertRaisesRegex(ValueError, "3,168"):
                risk.read(path)

    def test_heatmap_dimensions(self):
        data = self.rates_data()
        fig = risk.rates(data, "cash")
        self.assertEqual(len(fig.axes), 4)
        for axis in fig.axes:
            self.assertEqual(axis.images[0].get_array().shape, (10, 3))
            self.assertEqual(axis.images[0].get_clim(), (0, 100))

    def test_invalid_percentage(self):
        data = self.rates_data()
        key = ("cash", "unrestricted", "fill_pct", "Immediate", "")
        for value in ("-1", "101", "nan", "inf"):
            data[key]["mean"] = value
            with self.assertRaises(ValueError):
                risk.rates(data, "cash")

    def test_invalid_sample_size(self):
        data = self.rates_data()
        key = ("cash", "unrestricted", "fill_pct", "Immediate", "")
        data[key]["n"] = "99"
        with self.assertRaises(ValueError):
            risk.rates(data, "cash")

    def test_paired_intervals(self):
        data = self.paired_data()
        fig = risk.paired(data)
        self.assertEqual(len(fig.axes), 1)
        self.assertEqual(len(fig.axes[0].collections), 6)

        key = ("child-quantity", "unrestricted", "shortfall_bps", "Immediate", "TWAP")
        data[key]["t_ci95_low"] = "2"
        with self.assertRaises(ValueError):
            risk.paired(data)


if __name__ == "__main__":
    unittest.main()
