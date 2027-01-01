# Pre-trade risk controls

This document records the original engineering design for
pre-trade risk management in the single-asset simulator.

The controls described here were subsequently implemented and
evaluated through 14,400 experimental observations.

See the [implementation research and experimental results](pre-trade-risk-research.md)
for observed behavior, validation methodology and limitations.

## Where decisions happen

Immediate uses a one-slice TwapExecutor. TWAP and POV both route children
through MarketSimulator::submitStrategyOrder. PortfolioLedger applies a
complete report after execution. Checking limits only when the ledger sees
the report would allow rejected trades to change the book.

1. Validate the parent once before scheduling any children.
2. At each submission time, advance the market as usual. Evaluate the child
   against the current book and the account including all earlier owned fills.
3. Reject before assigning a strategy order ID or mutating the book. Preserve
   earlier fills and elapsed background activity. Stop the remaining schedule
   on a risk rejection. A liquidity shortfall can still trigger a POV retry.
4. On approval, submit immediately with no intervening market event. Update
   the working account from actual trades in execution order.
5. Reconcile the final report against the opening account and working state.

Each strategy has its own account. One parent runs at a time per account.
Concurrent parents would require reservations and are outside this design.

## Configuration and decisions

RiskLimits holds optional, nonnegative integer caps. An absent cap disables
that check. Zero is an active limit. Equality passes. Reject invalid
configuration before running a simulation. Keep the existing unrestricted
execution path as the default, including its validation and exceptions.

| Control | Unit | Scope |
| --- | --- | --- |
| Parent quantity | shares | Full request before slicing |
| Child quantity | shares | Each submission, including retries |
| Parent notional | cents | Cumulative absolute value of fills for this parent |
| Child notional | cents | Sum of executable trade values for this child |
| Long and short limits | shares | Separate nonnegative position magnitudes |
| Gross exposure | cents | Absolute inventory at the supplied risk mark |
| Cash buying power | cents | Optional requirement that buys leave cash at or above zero |
| Short selling | permission | Disabling it sets the effective short cap to zero |

PreTradeRiskManager reads inputs without changing them. RiskDecision records
approval or a stable RiskRejectionReason, scope, parent ID and, when applicable,
the attempted child sequence. Include measured and allowed values when
representable. A rejected attempt receives no exchange order ID.

Use the first applicable failure in this order for each evaluation. Check
arithmetic before using any derived value and return an arithmetic failure
immediately if it cannot be represented.

1. Invalid request, side, timing or remaining quantity
2. Parent or child quantity cap
3. Short permission, long cap, then short cap
4. Missing or invalid required price or unavailable execution preview
5. Parent notional, then child notional
6. Gross exposure
7. Cash buying power

Keep risk decisions separate from trade results. A rejected parent has no
execution report. A rejected child leaves a report of actual submissions
and a separate stop reason. Preserve the full residual quantity, including
unscheduled shares. Never classify a rejection as an exchange cancellation.

## Quantity and valuation rules

Let q be signed inventory, n the positive requested shares and s equal +1
for buys or -1 for sells. Check projected inventory q + s*n at parent admission
and for every child. This assumes full execution for position checks. A child
must fit within parent quantity less cumulative executed shares. Recompute
from actual fills after each submission.

Assess long and short magnitudes separately. When a side already exceeds
its cap, permit a strict reduction of that side even if it remains above
the cap. Any newly opened opposite side must satisfy its own cap. Apply
the same reduction rule to gross exposure using one common positive
integer-cent risk mark for current and projected positions. A missing mark
blocks a required exposure check. Revalue at each child decision. Market
moves between decisions can create breaches without an order.

For example, with 1,200 long shares, a long cap of 1,000 and a short cap
of 50, selling 100 reduces the breach. Selling 1,300 would open a short
of 100 and fails. Reductions never waive order limits or cash checks.

## Market orders and cash

A best quote cannot bound a multi-level market sweep. For hard monetary
checks, add a read-only depth preview using the same price and time
priority as matching. Aggregate executable fills only. Empty depth is a
valid zero-fill preview. An unavailable preview fails a required check.
No monetary check may rely solely on the arrival midpoint or last trade.

For example, a buy of 1,000 shares across 300 at 10,000 cents, 400 at
10,001 and 300 at 10,005 costs 10,001,900 cents. A cash balance of
10,000,000 cents fails the buying-power check despite covering the best
ask times the requested quantity.

Check the entire proposed sweep against the remaining parent budget and
child cap. Reject the whole child on excess. There is no automatic resizing.
The parent budget constrains realized spend or proceeds across children.
It makes no promise about future liquidity or full completion at admission.

For executable value V, projected cash is cash - s*V. A sale can improve
negative cash. A buy must leave nonnegative cash when cash enforcement is
enabled, including a buy to cover. Preserve signed 64-bit cents and shares.
Check multiplication, accumulation, subtraction and signed extrema before
evaluation. Avoid taking the signed absolute value of the minimum integer.

## Accounting and regression checks

Use a private working copy of the opening portfolio for child decisions.
Apply the finished report once to the authoritative ledger. Never apply
that report to the already updated working copy. Verify quantities, cash,
basis and P&L against replay. Treat a preview mismatch as a simulation
invariant failure and discard the inconsistent run.

GoogleTest coverage should include exact limits and one-unit violations,
zero and disabled caps, invalid inputs, overflow, reversals, partial fills,
empty books, multi-level sweeps, changing prices and POV retries. Verify
rejection preserves account state, book depth and the next order ID.
Exercise both sides and all three strategies. Confirm deterministic reasons
when multiple limits fail and reconcile reports after early stops.

With controls disabled, compare seeded execution reports and reproduce
historical CSV exports byte for byte. Report rejection counts, fill rates
and exposure together when studying enabled controls. A smaller position
can reduce measured drawdown simply because fewer shares executed.
