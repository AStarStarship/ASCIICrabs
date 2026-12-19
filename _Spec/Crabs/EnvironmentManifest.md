Status: Implemented
Reconciled: 2026-12-13

# Environment Manifest

`iGeek/EnvironmentManifest.h` declares the single struct every world publishes to
describe itself. The manifest is the **source of truth for shapes**: observation
count, action count, step limits and environment budget are read from it, not
hard-coded by the trainer.

## Fields

| Field | Type | Meaning |
|:------|:-----|:--------|
| `kind` | `ISC` | World family (`ManifestKind*`). |
| `domain` | `ISC` | Simulation domain (`ManifestDomain*`). |
| `reward_higher_is_better` | `BOL` | Direction of the reward signal. |
| `determinism` | `ISC` | `ManifestDeterminismSeeded` means same seed, same trajectory. |
| `observation_count` | `ISC` | Features per observation. |
| `action_count` | `ISC` | Discrete actions, or the product of the MultiDiscrete nvec. |
| `max_episode_steps` | `ISC` | Hard cutoff; reaching it sets `truncated`, not `terminated`. |
| `environment_count_max` | `ISC` | Environments one Gym instance may run in parallel. |
| `seam_number` | `ISC` | Which `_Seam` this world was built at. |
| `manifest_version` | `ISC` | `1` for the current struct; `2` adds agents and world state. |
| `action_space_kind` | `ISC` | Discrete or MultiDiscrete in v1.0. |
| `action_dim` | `ISC` | Continuous dims, or the number of MultiDiscrete sub-actions. |
| `action_nvec[]` | `ISC[]` | Per-dimension counts for MultiDiscrete. |
| `observation_dtype` | `ISC` | `ManifestObs*`; `FPC` is the v1.0 default. |
| `agents_per_env` | `ISC` | Agents sharing one environment (v2; v1 always 1). |
| `world_state_bytes` | `ISC` | Per-env private state (v2; v1 always 0). |

## Validation

`EnvironmentManifestValidate()` is the gate. A manifest is accepted only when the
counts are positive, the action space is one of the v1.0 kinds, and any
MultiDiscrete `action_nvec` entries are non-zero and consistent with
`action_count`. A world that fails validation must not be added to a Gym.

## Round trip

`EnvironmentManifestToDic()` / `ManifestDicToEnvironmentManifest()` convert
between the struct and the ASCII dictionary, and
`EnvironmentManifestPrintJson()` writes the dictionary as JSON using Puff and Ryu
(round-trip float printing). JSON is for humans and receipts; the binary
dictionary is what the Room stores.

`EnvironmentManifestDump()` / `EnvironmentManifestLoad()` copy the manifest into
and out of a Room Floor, so a world can be described without being instantiated.

## Composition and the Floor

A world composes a standalone `Environment`; the Room that hosts it owns the
Floor. Two invariants:

1. **Floor = Wall 0.** The Room's inline Floor dictionary is Wall 0. There is no
   separate zero-th wall to allocate; code that adds a "wall 0" is double-counting.
2. **The manifest is immutable during a run.** Changing shapes requires tearing
   the Gym down and rebuilding it; a running slab cannot be resized.

## Exports

Entry points that must stay visible across a shared-library boundary are declared
`_CrabsExport`. In the current code that is a small, explicit set; the rule is
that anything not marked is internal and may change ABI at any time.

## Reset semantics

- **Vectorized auto-reset.** When an environment terminates or truncates,
  `StepBatch` writes the final observation to `final_observations_` and then
  resets that environment in place. The reset observation is what the next step
  reads; the terminal observation is never lost.
- **Exact GAE.** Advantage estimation uses the `final_observations_` value for the
  terminal transition and a zero bootstrap for true terminals, so the advantage
  is exact rather than approximate.
- **`Cancel` / `Clear` / `EpisodeReset` / `HardReset`.** `EpisodeReset` starts a
  new episode with the stored seed; `HardReset` also re-seeds the world state;
  `Clear` empties episode state without touching configuration; `Cancel` stops
  in-flight work before teardown.

## v1.0 cutline

Supported action spaces: **Discrete** and **MultiDiscrete**. Continuous action
spaces are out of scope for v1.0 and must be rejected by validation rather than
silently coerced.

## Quarantine list

The following ASCIICrabs surfaces are quarantined: they exist, they are not
conformant, and new code must not depend on them. The list is explicit so that a
future change is a decision, not an accident.

- Void/`FPV`-style type modifiers that assume a 13-bit extended field.
- Legacy `TMD`/`TME` names for POD slots 15/19 (canonical names are `SSD`/`SSE`).
- Any code that treats the 1-byte `terminated`/`truncated` regions as 4-byte.

## Related

- [Slabs](../Data/Slabs.md) — the memory the manifest describes.
- [Types](../Data/Types.md) — the canonical type word.
- [Conformance Targets](ConformanceTargets.md) — what a world must ship to pass.
