# Single-asset portfolio accounting

**Design proposal · Phase 53.1**
This document defines the behavior to implement and test. The existing execution simulator remains the source of fills. The portfolio records what one simulated account owns and owes after those fills.

## Scope and assumptions

Start each independent strategy run with the same configurable, nonnegative cash balance and zero shares. Use a separate portfolio per strategy and seed. Carry state across orders only within one explicitly continuous account history.

Allow negative inventory and negative cash in the first simulation model. They represent a short position and a funding requirement respectively. The model imposes no buying-power checks, borrow limits, fees, dividends, interest or margin calls. It assumes immediate settlement. These choices let the ledger record every valid execution without changing matching behavior.

## Ownership and data flow

1. Read [ExecutionReport](../include/riskbook/ExecutionReport.hpp) in stored child order. Each [StrategyExecution](../include/riskbook/StrategyExecution.hpp) contains an [ExecutionResult](../include/riskbook/ExecutionResult.hpp).
2. For each result, consume its trades in recorded order. Current strategy children take liquidity. Use [Trade](../include/riskbook/Trade.hpp) fields `takerSide`, `quantity` and `price` after checking that the child belongs to the account's parent order. A future maker strategy will need explicit ownership logic.
3. Submit each owned fill once. A child may sweep several prices. A retry can request previously unfilled shares. Neither the requested quantity nor the retry itself moves cash. Exclude background trades, cancellations, resting quantities and unexecuted residuals.
4. Keep ingestion separate from the ledger. The caller owns exactly-once delivery. A future report adapter should track a stable run, report, child and trade index for replay protection. A taker order ID alone cannot identify a fill.
5. Validate the entire report and stage its updates before committing them. A rejected report must leave the account and replay tracking unchanged. Preserve the fixed-schedule and retry rules used by [ExecutionMetrics](../src/ExecutionMetrics.cpp).

## Proposed C++ boundary

| Component | Responsibility | First phase |
| --- | --- | --- |
| Portfolio | Own opening cash, current cash and signed position. Apply one validated fill atomically. | 53.2 |
| Cost basis | Track weighted average entry price and cumulative realized profit and loss (P&L). | 53.3 |
| PortfolioSnapshot | Return an immutable view of balances, valuation and P&L at a supplied mark. | 53.4 |
| Report adapter | Validate and replay the account's fills from a complete report. | 53.5 |

Keep the matching engine independent of portfolio state. The initial ledger needs only opening cash, a fill operation accepting side, price and quantity, and read-only balance accessors. It must not infer trades from summary statistics.

## Cash and position

Reuse [RiskBook types](../include/riskbook/Types.hpp). Prices are positive integer cents per share. Fill quantities are positive whole shares. Cash is a signed 64-bit count of cents. Position is a signed share count. A positive position is long, a negative position is short and zero is flat.

For price `p`, quantity `q` and side sign `s` (+1 buy, −1 sell), compute

```text
notional = p × q
next_cash = cash − s × notional
next_position = position + s × q
```

Reject invalid sides, nonpositive prices and nonpositive fill quantities with `std::invalid_argument`. A report with no trades is a valid no-op. Reject negative opening cash. Check that positive notional and both resulting balances fit their signed types before performing unsafe arithmetic. Throw `std::overflow_error` if any check fails. Never negate the minimum signed integer or take its signed absolute value. Commit all fields together after validation.

## Average entry and realized P&L

Use weighted average cost. Let `x` be the old signed position, `a` the old average entry in cents and `p` the new fill price.

| Fill effect | New average entry | Realized P&L increment |
| --- | --- | --- |
| Open from flat | Fill price | Zero |
| Increase an existing position | Weight the old average and fill price by their absolute quantities | Zero |
| Reduce without crossing zero | Keep the old average | Closed shares × sign(x) × (p − a) |
| Close exactly | Unavailable | Same closing formula |
| Reverse direction | Fill price for the new residual position | Same formula on the old position only |

For opposing fills, closed shares equal the smaller of the old position magnitude and the fill quantity. Realized P&L accumulates across closes. Use extended precision for fractional-cent averages and P&L, convert before multiplying, and reject non-finite results. Round only for presentation. Cash and inventory remain exact.

## Valuation and reconciliation

Supply a positive finite mark in cents. A valid two-sided midpoint can include a half-cent. Convert each quote before adding to avoid integer overflow. A mark changes the snapshot only.

```text
market value   = position × mark
equity         = cash + market value
unrealized P&L = position × (mark − average entry)
total P&L      = equity − opening cash
```

When flat, market value and unrealized P&L are zero, and equity equals cash even without a mark. With an open position and no mark, leave market value, equity, unrealized P&L and equity-based total P&L unavailable. Continue reporting cash, inventory, cost basis and realized P&L. Reject explicitly invalid marks.

For a valid valuation, total P&L must reconcile to realized plus unrealized P&L within floating-point tolerance. Check integer balances exactly. For small fixtures use an absolute tolerance of 0.000001 cent on fractional calculations. Include scale-aware tolerance tests for large positions.

[Implementation shortfall](implementation-shortfall.md) separately measures execution against an arrival benchmark. An unfilled share can contribute opportunity cost there. It never enters portfolio inventory or creates a cash transfer. Posting shortfall as another expense would double count execution effects.

## Worked acceptance case

All money in this table is in dollars. Start with $1,000 cash and mark at $11 after every event. The constant mark makes it easy to isolate the effect of each fill.

| Event | Cash | Shares | Average entry | Realized P&L | Unrealized P&L | Equity |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Open account | 1,000 | 0 | — | 0 | 0 | 1,000 |
| Buy 10 at $10 | 900 | 10 | 10 | 0 | 10 | 1,010 |
| Buy 10 at $12 | 780 | 20 | 11 | 0 | 0 | 1,000 |
| Sell 5 at $13 | 845 | 15 | 11 | 10 | 0 | 1,010 |
| Sell 20 at $12 | 1,085 | −5 | 12 | 25 | 5 | 1,030 |
| Buy 5 at $10 | 1,035 | 0 | — | 35 | 0 | 1,035 |

The 20-share sale closes 15 long shares and opens five short shares. Only the 15 closed shares realize profit at that step. Covering the short realizes another $10.

## Regression plan

- **53.2** Check initialization, both sides, partial and multiple fills, short inventory, negative cash, invalid inputs, signed boundaries and unchanged state after failure.
- **53.3** Check both reversal directions, partial reductions, exact closes, reopening, fractional average cost and repeated round trips.
- **53.4** Check half-cent marks, missing marks, flat valuation, unchanged state on revaluation and the equity identity at each row above.
- **53.5** Check empty reports, multi-level sweeps, retries, malformed later children, duplicate delivery and independent strategy runs. Reconcile the signed position to executed shares and cash to the sum of owned trade notionals.

Risk limits, equity time series and distributional risk estimates follow once these accounting checks pass.
