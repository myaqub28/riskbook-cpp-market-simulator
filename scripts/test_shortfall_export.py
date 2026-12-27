"""Regression tests for the RiskBook strategy CSV exporter."""

import csv
import math
import os
import subprocess
import tempfile
import unittest

from pathlib import Path


PROJECT_ROOT = Path(__file__).resolve().parents[1]

EXECUTABLE = Path(
    os.environ.get(
        "RISKBOOK_STRATEGY_EXECUTABLE",
        PROJECT_ROOT / "build" / "riskbook_strategy_experiments",
    )
).resolve()


STANDARD_COLUMNS = [
    "seed",
    "strategy",
    "side",
    "parent_quantity",
    "warmup_seconds",
    "execution_seconds",
    "arrival_rate",
    "twap_slices",
    "pov_observations",
    "participation_bps",
    "executed_quantity",
    "unfilled_quantity",
    "child_order_count",
    "trade_count",
    "fill_rate",
    "fully_executed",
    "arrival_midpoint",
    "average_execution_price",
    "execution_cost_dollars",
    "execution_cost_bps",
    "external_traded_volume",
    "realized_participation_rate",
]

SHORTFALL_COLUMNS = [
    "terminal_midpoint",
    "opportunity_cost_dollars",
    "opportunity_cost_bps",
    "implementation_shortfall_dollars",
    "implementation_shortfall_bps",
]

EXPANDED_COLUMNS = STANDARD_COLUMNS + SHORTFALL_COLUMNS


class ShortfallExportTests(unittest.TestCase):

    @classmethod
    def setUpClass(cls):
        if not EXECUTABLE.is_file():
            raise FileNotFoundError(
                f"Strategy executable not found: {EXECUTABLE}"
            )

        cls.temporary_directory = tempfile.TemporaryDirectory()

        cls.addClassCleanup(
            cls.temporary_directory.cleanup
        )

        cls.directory = Path(
            cls.temporary_directory.name
        )

        cls.standard_path = cls.directory / "standard.csv"

        cls.expanded_path = cls.directory / "expanded.csv"

        cls.generate(
            cls.standard_path,
            "baseline",
        )

        cls.generate(
            cls.expanded_path,
            "baseline",
            "--shortfall",
        )

        cls.standard = cls.read_csv(cls.standard_path)
        cls.expanded = cls.read_csv(cls.expanded_path)

    @classmethod
    def generate(cls, path, *arguments):
        result = subprocess.run(
            [
                str(EXECUTABLE),
                str(path),
                *arguments,
            ],
            cwd=cls.directory,
            capture_output=True,
            text=True,
            timeout=180,
            check=False,
        )

        if result.returncode != 0:
            raise RuntimeError(
                f"Generator failed with exit code "
                f"{result.returncode}\n"
                f"{result.stdout}\n"
                f"{result.stderr}"
            )

        if not path.is_file():
            raise FileNotFoundError(
                f"Generator did not create {path}"
            )

    @staticmethod
    def read_csv(path):
        with path.open(
            encoding="utf-8",
            newline="",
        ) as file:
            return list(csv.reader(file))

    def assert_rejected(self, filename, *arguments):
        path = self.directory / filename

        result = subprocess.run(
            [
                str(EXECUTABLE),
                str(path),
                *arguments,
            ],
            cwd=self.directory,
            capture_output=True,
            text=True,
            timeout=30,
            check=False,
        )

        self.assertEqual(
            result.returncode,
            1,
            msg=result.stdout + result.stderr,
        )

        self.assertFalse(path.exists())
        self.assertTrue(result.stderr.strip())

    def test_standard_schema(self):
        self.assertEqual(len(self.standard), 301)

        self.assertEqual(
            self.standard[0],
            STANDARD_COLUMNS,
        )

        for line, row in enumerate(
            self.standard[1:],
            start=2,
        ):
            with self.subTest(line=line):
                self.assertEqual(len(row), 22)

    def test_expanded_schema(self):
        self.assertEqual(len(self.expanded), 301)

        self.assertEqual(
            self.expanded[0],
            EXPANDED_COLUMNS,
        )

        for line, row in enumerate(
            self.expanded[1:],
            start=2,
        ):
            with self.subTest(line=line):
                self.assertEqual(len(row), 27)

    def test_default_standard_matches_explicit_baseline(self):
        path = self.directory / "default_standard.csv"

        self.generate(path)

        self.assertEqual(
            path.read_bytes(),
            self.standard_path.read_bytes(),
        )

    def test_default_shortfall_matches_explicit_baseline(self):
        path = self.directory / "default_shortfall.csv"

        self.generate(path, "--shortfall")

        self.assertEqual(
            path.read_bytes(),
            self.expanded_path.read_bytes(),
        )

    def test_original_measurements_are_preserved(self):
        self.assertEqual(
            len(self.standard),
            len(self.expanded),
        )

        for line, (standard, expanded) in enumerate(
            zip(
                self.standard,
                self.expanded,
                strict=True,
            ),
            start=1,
        ):
            with self.subTest(line=line):
                self.assertEqual(
                    standard,
                    expanded[:22],
                )

    def test_baseline_financial_fields_are_finite(self):
        for line, row in enumerate(
            self.expanded[1:],
            start=2,
        ):
            with self.subTest(line=line):
                record = dict(
                    zip(
                        EXPANDED_COLUMNS,
                        row,
                        strict=True,
                    )
                )

                for column in SHORTFALL_COLUMNS:
                    value = record[column]

                    self.assertNotEqual(
                        value,
                        "",
                        msg=column,
                    )

                    self.assertTrue(
                        math.isfinite(float(value)),
                        msg=column,
                    )

                self.assertGreater(
                    float(record["terminal_midpoint"]),
                    0.0,
                )

    def test_completed_baseline_shortfall_equals_execution_cost(self):
        for line, row in enumerate(
            self.expanded[1:],
            start=2,
        ):
            with self.subTest(line=line):
                record = dict(
                    zip(
                        EXPANDED_COLUMNS,
                        row,
                        strict=True,
                    )
                )

                self.assertEqual(
                    int(record["unfilled_quantity"]),
                    0,
                )

                self.assertEqual(
                    float(record["opportunity_cost_dollars"]),
                    0.0,
                )

                self.assertEqual(
                    float(record["opportunity_cost_bps"]),
                    0.0,
                )

                self.assertTrue(
                    math.isclose(
                        float(record["execution_cost_dollars"]),
                        float(
                            record[
                                "implementation_shortfall_dollars"
                            ]
                        ),
                        rel_tol=1e-10,
                        abs_tol=1e-8,
                    )
                )

                self.assertTrue(
                    math.isclose(
                        float(record["execution_cost_bps"]),
                        float(
                            record[
                                "implementation_shortfall_bps"
                            ]
                        ),
                        rel_tol=1e-10,
                        abs_tol=1e-8,
                    )
                )

    def test_rejects_unknown_option(self):
        self.assert_rejected(
            "unknown_option.csv",
            "baseline",
            "--invalid",
        )

    def test_rejects_duplicate_shortfall_option(self):
        self.assert_rejected(
            "duplicate_shortfall.csv",
            "--shortfall",
            "--shortfall",
        )

    def test_rejects_unknown_experiment_mode(self):
        self.assert_rejected(
            "unknown_mode.csv",
            "unknown-mode",
            "--shortfall",
        )

    def test_rejects_excess_arguments(self):
        self.assert_rejected(
            "excess_arguments.csv",
            "baseline",
            "--shortfall",
            "extra",
        )

    def test_rejects_missing_output_path(self):
        result = subprocess.run(
            [str(EXECUTABLE)],
            cwd=self.directory,
            capture_output=True,
            text=True,
            timeout=30,
            check=False,
        )

        self.assertEqual(result.returncode, 1)
        self.assertIn("Usage:", result.stderr)


if __name__ == "__main__":
    unittest.main()