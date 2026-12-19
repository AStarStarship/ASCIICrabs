Status: Implemented
Reconciled: 2026-12-13

# Gym Slabs

A **slab** is one caller-owned, 64-byte-aligned block of memory that holds every
per-step array a parallel Gym needs. The layout is computed, never guessed:
`iGeek/GymSlabLayout.h::GymSlabLayoutCompute()` returns a `GymSlabLayout`
describing each region offset. This document is normative for that layout.

## Region order

Regions appear in this order; each region base is rounded up to a 64-byte
multiple by `GymSlabAlign64()`.

| Region | Element type | Words | Notes |
|:-------|:-------------|:------|:------|
| observations | `FPC` | env_count * observation_count | Stride-1 SoA, row-major `[env][feature]`. |
| actions | `ISC` | env_count * action_count | Written by the policy each step. |
| rewards | `FPC` | env_count | |
| terminated | `IUA` | env_count | **1 byte per env**, accessed as `BOL`. `GymSlabLayout.h` sizes this region with `sizeof(IUA)` and `static_assert(sizeof(IUA) == 1 && sizeof(BOL) == 1)` fails the build if either typedef drifts. |
| truncated | `IUA` | env_count | **1 byte per env**, accessed as `BOL`. Same assert as `terminated`. |
| action_mask | `FPC` | env_count * action_count | v1.0 lock: `FPC`. A 1-byte `IUA` mask is a v1.1 change and must not be mixed into a v1.0 build. |
| final_observations | `FPC` | env_count * observation_count | Observation at the terminal step, before auto-reset. |
| rng | `ISX` | env_count | Per-environment PRNG state word. |
| agent_env_id | `ISC` | total_agents | Maps agent index to owning environment. |
| world_state | opaque | env_count * world_state_bytes | v1 manifests set `world_state_bytes = 0`. |

`total_bytes` is the 64-byte-aligned sum and is the only number a caller needs in
order to size the block.

## Why stride-1 and not per-env 64-byte rows

Per-environment 64-byte alignment is impossible for the 4-byte reward and 1-byte
terminated regions without destroying the dense stride-1 layout that DLPack
consumers require. The design therefore keeps every tensor 100% dense and
stride-1, and buys false-sharing freedom a different way: a multi-thread
`StepBatch` partitions environments into **contiguous chunks whose boundaries are
multiples of 64 environments**. Since 64 x 1 B = 64 B and 64 x 4 B = 256 B, every
region boundary between threads lands on a cache line. No MESI traffic, no
padding inside the tensors.

## Ownership and lifetime

- The slab is **caller-owned** or allocated through `RAMFactory`. The Gym never
  calls `new`/`malloc` on the step path; zero allocations per step is a hard
  requirement, not a goal.
- Release is tombstoned: a freed factory block is recorded as a tombstone rather
  than returned to the OS mid-run, so in-flight readers cannot observe recycled
  bytes.
- Deleting a slab while a policy holds a pointer into it is undefined behaviour.
  `Cancel` is the supported way to stop in-flight work before teardown.

## Poison and determinism

- Padding between regions is poisoned with `0xA5` and freed/tombstone regions
  with `0x5A`. Determinism tests may assert on the poison pattern; a build that
  writes into padding is a bug.
- Numerical determinism requires `-fno-fast-math -ffp-contract=off`. Fast-math
  and FMA contraction change the last bits of `FPC`/`FPD` results and therefore
  change rewards, which breaks seed-for-seed reproducibility.

## DLPack export

| ASCII type | DLPack dtype |
|:-----------|:-------------|
| `FPC` | `kDLFloat`, bits 32 |
| `FPD` | `kDLFloat`, bits 64 |
| `ISC` | `kDLInt`, bits 32 |
| `IUC` | `kDLUInt`, bits 32 |
| `ISD` | `kDLInt`, bits 64 |
| `IUD` | `kDLUInt`, bits 64 |
| `BOL` | `kDLUInt`, bits 8 |

Export is a **non-owning borrow**: the `DLManagedTensor` the Gym hands out
references the caller's slab and sets a deleter that only clears the Gym's
bookkeeping. The consumer must not free the buffer, and must not outlive it.

## PRNG identity

The `rng` region stores one `ISX` per environment. `PRNGState(env)` with
`env == 0` is the identity element of the seeding scheme: a run seeded with
`PRNGState(0)` reproduces the same episode sequence as a single-environment run
with the same seed. Every environment must advance its own state in `Reset` and
in `Step`; sharing one generator across environments makes the run
non-reproducible under any change of `env_count`.

## Serialization

JSON receipts and manifests are produced by Puff plus Ryu (`RyuD2S_N` shortest
round-trip). Two rules follow from that:

1. A float printed by the engine must round-trip to the identical bit pattern.
2. A serializer that needs more than `RyuDoubleStringLengthMax` (25) bytes for an
   `FPD`, or `RyuFloatStringLengthMax` (16) for an `FPC`, has a bug: the Ryu
   wrapper returns nil rather than truncating, and callers must treat nil as a
   failure instead of printing an unterminated buffer.

## Related

- [EnvironmentManifest](../Crabs/EnvironmentManifest.md) — the shapes that drive
  the layout.
- [Telemetry](../Protocol/Telemetry.md) — how a slab crosses a process boundary.
- [Types](Types.md) — the canonical type word these element types come from.
