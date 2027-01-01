"""Synthetic checks independent of the compiled exporter and generated files."""

import io
import unittest

from validate_risk import FIELDS, check_row, design, validate


class RiskValidationTest(unittest.TestCase):
    def setUp(self):
        self.config = next(design())[2]
        self.row = dict.fromkeys(FIELDS, "")
        self.row.update(
            strategy="Immediate", side="buy", parent_quantity="10000",
            reference_price_cents="10000", arrival_rate="100", warmup_seconds="60",
            execution_seconds="120", twap_slices="12", participation_bps="1000",
            pov_observations="12", opening_cash_cents="200000000", enforce_cash="0",
            outcome="completed", submitted_children="1", executed_quantity="10000",
            remaining_quantity="0", fill_rate="1", executed_notional_cents="100010000",
            trade_count="2", external_volume="200000", participation_rate="0.05",
            average_execution_price_usd="100.01", arrival_midpoint_usd="100",
            terminal_midpoint_usd="100.005", execution_cost_usd="100",
            execution_cost_bps="1", opportunity_cost_usd="0", opportunity_cost_bps="0",
            shortfall_usd="100", shortfall_bps="1", cash_cents="99990000",
            position="10000", average_entry_cents="10001", mark_cents="10000.5",
            market_value_cents="100005000", equity_cents="199995000",
            realized_pnl_cents="0", unrealized_pnl_cents="-5000", total_pnl_cents="-5000")

    def test_valid_fractional_mark(self):
        check_row(self.row, self.config, 100)

    def test_accounting_corruption(self):
        for field in ("cash_cents", "equity_cents", "position", "total_pnl_cents",
                      "average_entry_cents", "shortfall_bps", "execution_cost_usd",
                      "opportunity_cost_usd", "fill_rate", "remaining_quantity"):
            with self.subTest(field=field), self.assertRaises(ValueError):
                check_row({**self.row, field: "99"}, self.config, 100)

    def test_nonfinite(self):
        for value in ("nan", "inf", "-inf"):
            with self.subTest(value=value), self.assertRaises(ValueError):
                check_row(dict(self.row, mark_cents=value), self.config, 100)

    def test_pov_capacity(self):
        row = dict(self.row, strategy="POV", external_volume="80000", participation_rate="0.125")
        with self.assertRaisesRegex(ValueError, "POV capacity"):
            check_row(row, self.config, 100)

    def test_parent_denial_has_no_terminal(self):
        row = dict(self.row, outcome="parent_rejected", max_long_position="9999",
                   submitted_children="0", executed_quantity="0", remaining_quantity="10000",
                   fill_rate="0", executed_notional_cents="0", rejection_measured="10000",
                   rejection_allowed="9999", rejection_reason="LongPositionExceeded")
        row.update(dict.fromkeys(FIELDS[29:], ""))
        config = (200000000, None, None, 0, 9999, None)
        check_row(row, config, 100)
        with self.assertRaisesRegex(ValueError, "equity_cents"):
            check_row(dict(row, equity_cents="0"), config, 100)

    def test_partial_cash_stop(self):
        row = dict(self.row, strategy="TWAP", submitted_children="6",
                   executed_quantity="5000", remaining_quantity="5000",
                   fill_rate="0.5", executed_notional_cents="50005000",
                   opening_cash_cents="50005000", enforce_cash="1", cash_cents="0",
                   position="5000", market_value_cents="50002500", equity_cents="50002500",
                   unrealized_pnl_cents="-2500", total_pnl_cents="-2500",
                   participation_rate="0.025", execution_cost_usd="50",
                   opportunity_cost_usd="25", opportunity_cost_bps="0.25",
                   shortfall_usd="75", shortfall_bps="0.75", outcome="child_rejected",
                   rejected_attempt="6", rejection_reason="InsufficientCash",
                   rejection_measured="8330833", rejection_allowed="0")
        config = (50005000, None, None, 1, None, None)
        check_row(row, config, 100)
        for field, value in (("rejection_allowed", "1"), ("rejection_measured", "0"),
                             ("rejected_attempt", "7"), ("shortfall_bps", "1.25")):
            with self.subTest(field=field), self.assertRaises(ValueError):
                check_row({**row, field: value}, config, 100)

    def test_truncated_file(self):
        with self.assertRaisesRegex(ValueError, "truncated"):
            validate(io.StringIO(",".join(FIELDS) + "\n"))

    def test_wrong_header(self):
        with self.assertRaisesRegex(ValueError, "header"):
            validate(io.StringIO("study,setting\n"))
