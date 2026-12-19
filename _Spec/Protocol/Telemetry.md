Status: Draft
Reconciled: 2026-12-13

# Telemetry

> **Status: Draft.** The slab and DLPack plane exists in `iGeek/GymSlabLayout.h`.
> The ring-buffer plane described below is specified here but is **not
> implemented in core**; `BInAttach` exists in `ASCIICrabs/BOut.hxx` and is
> proven by `ASCIICrabs/_Seams/17.Room.hxx`, but the `0xA7` frame header and the
> JSON receipt schema are design, not code. Do not cite this document as evidence
> that a wire format is live.

Telemetry has two planes, and they answer different questions.

## Plane 1 — in-process slab (implemented)

The slab described in [Slabs](../Data/Slabs.md) is exported as DLPack tensors by
non-owning borrow. A trainer that shares the process reads observations, rewards,
termination flags and masks with zero copies. This plane is for training loops,
not for logs.

## Plane 2 — out-of-process ring (draft)

When the trainer is a different process, telemetry crosses a single-producer /
single-consumer ring:

- `BInAttach(bin, bout, buffer, bytes)` attaches a `TBIn`/`TBOut` pair to a shared
  byte ring. One writer, one reader, no locks.
- Frames are length-prefixed and bounded by the ring size. A frame that does not
  fit is dropped and counted, never partially written.
- **`0xA7` frame header (draft).** A proposed single-byte magic for a telemetry
  frame, chosen because `0xA7` never appears as the first byte of a valid ASCII
  control word. This value is not yet used anywhere in the code and must be
  confirmed before implementation.
- Backpressure is a byte-sequence queue (BSQ) per direction: the producer writes
  while the queue has room, and the consumer drains in order.

## Receipts

A run emits a JSON receipt whose floats are written by Puff plus Ryu, so every
number round-trips bit-exactly.

Two counters must never be conflated:

| Field | Meaning |
|:------|:--------|
| `policy_seeds` | Seeds used to *train* or sample the policy. |
| `eval_episodes` | Episodes used to *measure* the policy. |

A receipt that reports one number for both is not a receipt, it is an average of
two different experiments.

## Comparing two rollouts

`iGeek/RolloutCompare.hxx` compares two Rooms, not two scripts. Two statistics are
reported together and must be read together:

1. **Exact McNemar** on the discordant pairs (episode-level win/loss), which is
   the correct test for paired binary outcomes.
2. **Paired bootstrap 95% confidence interval** on the mean difference, which
   shows the size of the effect rather than only its significance.

If the interval is wide and the sample is small, the receipt must carry
`low_power_warning: true`. A predeclared threshold is not a significance test, and
a point estimate without its interval is not a result.

## Related

- [Slabs](../Data/Slabs.md) — the in-process plane.
- [EnvironmentManifest](../Crabs/EnvironmentManifest.md) — the shapes the receipt
  quotes.
- [ConformanceTargets](../Crabs/ConformanceTargets.md) — the tests that must pass
  before a receipt is trusted.
