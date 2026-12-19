# ASCIICrabs AGENT_PLAN — Gaps + foundation-lock work for the iGeek RL-gym

Status: PLAN / GAPS LOG. Owner: low-level engineer.
- 2026-10-07: original gap log (Gap 1–5 below).
- 2026-12-13: spec-reconciliation + code-hygiene rulings appended (final section).
Source: building the iGeek AI-gym API (`~/AStarStarship/iGeek/`) on top of the
latest ASCIICrabs no-stdlib C++23 type system. This file records the
ASCIICrabs-layer functions/fixes that the iGeek RL-gym work is **blocked on or
needs**. It is a gap log, not a full upstream plan — upstream (Crabs) stays
read-only for the iGeek teams; these are requests for a future upstream change.

## Gap 1 (CRITICAL, verified 2026-10-07) — `TRoom` does not instantiate

`TRoom<ROM_A>` (defined in `Room.hpp`) **fails to compile** when any concrete
instantiation is forced. Verified by compiling a probe TU that derives a class
from `TRoom<CHD, CHD>` against the latest tree (GCC 13, C++23). The errors:

```
Room.hpp:332:22: error: cannot convert ‘const ISC*’ {aka ‘const int*’} to
               ‘const DTB*’ {aka ‘const short int*’} in initialization
      "Room", OpFirst('A'), OpLast('A'), ...
Room.hpp:341:18: error: cannot convert ‘const ISC*’ ... to ‘const DTB*’ ...
Room.hpp:348:22: error: ‘OpPush’ was not declared in this scope
      return OpPush(this, crabs);
Room.hpp:310:18: error: ‘class _::TDoor<int>’ has no member named ‘ExecAll’;
               did you mean ‘Exec’?
      this_->ExecAll();
```

Three distinct upstream bugs in `TRoom::Main`/`Star`:
1. **`OpFirst`/`OpLast` arg-type mismatch** — they are being passed
   `const ISC*` where the caller signature wants `const DTB*` (short). The
   `'A'`/`'{'`/`';'` literals are `ISC`-typed; the Op header they flow into is
   `DTB`-typed. Either the literals need a `DTB` cast or the Op header type is
   wrong.
2. **`OpPush` not declared** — `TRoom::Star` calls `OpPush(this, crabs)` but
   `OpPush` has no declaration visible at that point (it is not in scope from
   `Op.hpp`/`Op.h` as included). Either it was renamed/moved or the include is
   missing.
3. **`TDoor` has no `ExecAll`** — `TRoom::Main` calls `this_->ExecAll()` but
   `TDoor<int>` only has `Exec`. `ExecAll` was presumably a batch method that
   got removed/renamed.

**Impact:** every iGeek env/gym that inherited `Room` (now `TRoom`) is broken.
This is the same blocker that forced `iGeekCardsWorld`'s `BlackjackEnv` to be
**standalone** (not `public TRoom`). The iGeek framework migration
(2026-10-07) made `Env`/`Gym`/`Multiverse`/`EnvGoal`/`EnvReward` standalone
for the same reason.

**Fix (upstream):** repair `TRoom::Main`/`Star` so a concrete
`TRoom<CHD, CHD>` (or any `TRoom<...>`) instantiates cleanly. Then the iGeek
env/gym base classes can be re-wrapped in `TRoom` to restore the Script2
data-node role (storing percepts/actions as Crabs datums). Until then, worlds
stay standalone.

**Ask:** either (a) fix the three bugs so `TRoom` instantiates, or (b) confirm
`TRoom::Main`/`Star` are intentionally broken/unused and we should drop the
Script2 data-node inheritance entirely and make `Env`/`Gym` permanently
standalone.

## Gap 2 (needed) — No tensor / linear-algebra primitive

The tensor format must be ported to be BLAS compatible. The inteiton of this library was for hetergenious multi-processing but had skill issues. It has to work with MLK, we're on Intel system. ASCII Crabs is CPU only, it's the Chinse Room ABSTRACT Stack Machine, it's a microframework to build other languages and frameworks with. CrabsTK is the Concrete framework. File doesn't count because it's a Linux primative stream IO, so we just emulate that with Crabs Door Sloot BIn/BOut by feeding B-Sequence Expressions through the slot in the door. These messages must be universally compatible, and BLAS is that. My storing of dynamic array dimensions isn't total trash, but it's unfinished, it's more for build-time tool.

ASCIICrabs has POD types (`FPC`/`FPD`/`ISC`/`CHA`...), containers (`TStack`,
`ALoom`, `AArray`), and RNG, but **no tensor type and no linear-algebra
kernels**. The iGeek policy (`TTransformer`, compact transformer) and
PPO loop (`TPPO`) need, at minimum:

- A row-major float buffer with shape: `TTensor{FPC* data_, ISC rows_,
  ISC cols_}` (the iGeek `Tensor.h` defines this POD; it currently lives in
  iGeek, but it is a generic primitive that belongs upstream).
- Kernels (CPU FPC, no CUDA): `MatMul`, `Softmax`, `LayerNorm`, `Relu`, `Add`,
  `Scale`, `RowLogSumExp`. A fused GPU kernel does these in one pass; on
  CPU they can start as plain loops.

**Impact without it:** the iGeek policy/PPO has to hand-roll these in
iGeek-space (they are declared in `iGeek/Tensor.h`; the implementations are
the next milestone). That works, but it duplicates a generic capability every
RL/ML world would need.

**Ask:** add a `TTensor` POD + the list of elementwise/linear kernels to
ASCIICrabs (a `Tensor.hxx`/`Tensor.hpp`), so any iGeek world doing ML can use
them without copying them. Keep them no-stdlib (plain `FPC*` loops, no
`<vector>`/`<cmath>`-beyond-`sqrt`/`exp`).

## Gap 3 (needed) — Deterministic seeded RNG (partially present)

Our Random number generator needs to be programmed, it's an LSTM RNG CPU only design using a running XOR after every floating point division instruction, so use templates for this. We don't need a large LSTM for this, we get the numbers by training a small number of perceptrons, each algoirhm feeding the running_xor in, you do Netwons algoirhm and we do some basic RNG stats.

## Gap 4 (nice-to-have) — bf16 / low-precision activation path

Reference GPU PPO implementations run the transformer in **bf16**
(`uint16_t` with `f32_to_bf16`/`bf16_to_f32`) for throughput. We are
CPU/console for now, so `FPC` (float32) is the starting precision. But if any
world later wants bf16 activations (or we move to GPU), a `bf16` type
(`IUB`-packed with the two conversion helpers) would belong upstream.

**Ask (low priority):** add a `bf16` POD + `f32_to_bf16`/`bf16_to_f32` if the
throughput case ever justifies it. Not a blocker for the current CPU milestone.

## Gap 5 (needed for console diagnostics) — `ROut` has no `operator<<` for `FPC`/`FPD`

Verified 2026-10-07 (iGeekCardsWorld M3, transformer policy): `RefOut() << <FPC>`
and `RefOut() << <FPD>` **print nothing** (empty). The `ROut` stream overloads
exist for the integer PODs (`ISC`, `IUD`, `IUC`, ...) and `CHA*`, but there is no
working overload for the float types. This breaks any console diagnostic that
wants to print a float (rewards, logits, losses, hyperparameters) — the iGeek
RL-gym work has to cast `FPC` to `ISC` and scale by 1000 as a workaround.

**Impact:** every RL/training world that logs floats to the console is affected.
The PPO loop (M5) and the train seam (M6) both want to print reward/loss/KL
curves; right now they can't print the actual float values.

**Ask:** add `ROut::operator<<(FPC)` / `operator<<(FPD)` (a fixed-decimal
printer, e.g. 6 significant digits) to `ROut.hxx`. Low risk, high value for any
numeric/console work.


## What is NOT an ASCIICrabs gap (handled in iGeek)
- The RL *algorithm* (PPO, GAE, clipped loss, value-clip, entropy) lives in
  iGeek (`PPO.h`, `Policy.h`) — it is domain logic, not a core primitive.
- The vectorized env contract (`Gym` batch arrays) lives in iGeek (`Gym.h`).
- The transformer policy specifics live in iGeek (`Policy.h` /
  `TTransformer`) once the tensor primitive lands.

## Verification note
The `TRoom` instantiation failure (Gap 1) was verified with a throwaway probe
TU that included the migrated iGeek headers and derived from
`TRoom<CHD, CHD>`; the compile errors above are the exact GCC 13 / C++23
output. After making the iGeek env/gym classes standalone (removing the
`TRoom` base), the same probe compiles clean (exit 0) with zero warnings from
the iGeek headers (the 10 warnings are all pre-existing upstream ASCIICrabs
noise). Probe artifacts were removed after verification.

## 2026-12-13 — iGeek gym foundation lock (spec reconciliation + code hygiene)

Owner: low-level engineer. Source: audit of `_Spec/**` + the frontier rulings (Q1-Q7)
+ the iGeek 10-point shape/API checklist + 14 spec decisions. These are the
ASCIICrabs-layer changes that make ASCIICrabs a stable, zero-copy, bit-reproducible
foundation for iGeek v1.0. Two strictly separated doc/code stages, and the code stage
is itself split by risk (2A zero-behavior, 2B type-value/ABI).

### Preflight findings (read-only, verified this session — read before trusting any ruling)

1. **EB is not a 1-bit flag in the live tree.** `ATypeEBBit0 = 12` but
   `EBES = 3`, so `ATypeESBase = EBES << 12 = 0x3000` occupies **b13:b12**, while
   `ATypeMDMask = 0x6000` occupies **b14:b13**. Bit 13 is claimed by both the MD field
   and the ES base. The proposed zero-overlap layout
   (`b15 CNS | b14:b13 MD | b12 EB | b11:b9 MT | b8:b7 SW | b6:b5 VT | b4:b0 POD`)
   is therefore a **target, not a description of the code**. Reaching it means
   `EBES 3 -> 1`, which moves `ATypeESBase` from `0x3000` to `0x1000` and changes every
   ES code derived from it: `_STA`, `_STB`, `_STC` and the `_CNS_ST*` variants.
   Consumers: `Stringf.hxx:980-1057`, `Stringf.hpp:600-606`, `AType.hxx:274-284,411-417`,
   `_Seams/04.Uniprinter.hxx:275`. Note `ATypePack` (`AType.hxx:127-142`) never sets EB: it
   ORs pod|vt<<5|sw<<7|mt<<9|mod<<13, i.e. the packed path already matches the target
   layout. The collision exists only on the ES path, where `ATypeESBase` (0x3000) is OR-ed
   into a type word and sets b13 on top of MD. That is a type-value change, not a doc fix —
   Stage 2B.
2. **`TATypePODs` is a char-tuple table** (`AType.hpp:509`), consumed only for display
   (`Uniprinter.hpp:692-914`, `_Seams/04.Unprinter.hxx:275`). Renaming `"TMD"/"TME"`
   and `"EPa".."EPl"` changes printed diagnostics, not type values; no string literal
   of those names exists in ASCIICrabs, CrabsTK or iGeek.
3. **`_Release.h` defines `_RReturn(value)` twice** in the same unconditional block:
   line 112 `return;` and line 114 the `TestFunctionLine(...) return;` wrapper. The
   second silently redefines the first (macro-redefinition diagnostic). `_Debug.h:141`
   shows the intended body, so line 112 is the stale one to delete; do not delete 114.
4. **`TMS`** is one typedef (`_ConfigFooter.h:238`, currently `IUD`) plus one comment in
   `CrabsTK/_Seams/IPC/_Config.h:10`. No arithmetic call sites in the three repos, so
   the blast radius is small, but unsigned -> signed is still a semantic change.
5. **`AErrorYourMomUnderflow` / `AErrorYourMomOverflow`** are definitions only
   (`_ConfigHeader.h:608,617`); `AErrorInvalidenquiry` is a definition only (589). No
   call sites in the three repos.
6. **`action_mask_` is `FPC` at every live site** (Gym, 12 worlds, seam tests). Locked
   `FPC` for v1.0; 1-byte `IUA` mask compaction is a v1.1 optimization.

### Locked rulings (apply across `_Spec/**`)

1. **16-bit type word** — document the target layout
   `b15 CNS | b14:b13 MD | b12 EB | b11:b9 MT (3b, 8 classes) | b8:b7 SW | b6:b5 VT | b4:b0 POD`
   and state the live-tree caveat from preflight (1): current `EBES=3` makes EB a 2-bit
   field overlapping MD's low bit. When EB==1 the low 12 bits are an Extended ID
   (EM 0..511, ES 512..4095); MD and CNS stay intact. MD = NIL / PTR / PTI(CrabsIndex) /
   CTX(UserDefined). Retire the 13-bit FPd/CHd/ISd void encoding and the 8192 bound.
2. **POD naming**: slot 15 = SSD, slot 19 = SSE (retire TMD/TME). Slots 20..31 =
   PCa..PCl (retire EPa..EPl; GWA..GWL = SCRIPT 2.0 / Reserved). Vector classes
   VHT / ARY / SCK / MTX.
3. **Timestamps fixed-width, never CPU-relative**: TMC = IUC (32b), TMS = ISD
   (64b signed), SSD = IUD, SSE = IUE. Deprecate TMD/TME.
4. **BSQ / framing**: BSQ type descriptor = fixed 16-bit DTB (little-endian), not 8-bit.
   `RPCProtocol.md` section 1.2 `payload_length` = fixed 4-byte IUC, not VUC.
5. **Integrity**: in-memory SPSC rings = 16-bit HashIUB (correct every "8-bit rolling
   hash" claim); wire/disk (0xA7 frame, TRecord) = IEEE 802.3 CRC-32 only
   (poly 0xEDB88320, init/xorout 0xFFFFFFFF, "123456789" -> 0xCBF43926). Delete CRC-16
   and its broken 0xBF05 / 0x8408 vectors.
6. **Automata**: `GroupAutomata.md` -> Reset Monoid. `A = A * B` is a deterministic
   monoid action; Reset is a right-zero element, not an inverse.
7. **ATypeEXSTotal = 52**: document as 40 misaligned-slot + 12 illegal-NIL combinations;
   the 14 implemented ES codes (`_VSB.._CNS_PTR`) stay frozen; new extended types route
   through EB==1 only.
8. **v1.0 slab flag types**: `terminated_` / `truncated_` = 1-byte IUA (0/1), never
   4-byte BOL. `action_mask_` = FPC [env_count][action_count] (see preflight 6).

### Stage 1 — docs-only `_Spec/**` reconciliation (zero code edits)

Batched so a context break cannot strand the tree half-edited:
- **1A** ground truth: one canonical type table in `_Spec/Data/Types.md` generated from
  `_ConfigHeader.h` + `AType.hpp`; author `_Spec/Data/Slabs.md`,
  `_Spec/Crabs/EnvironmentManifest.md`, `_Spec/Protocol/Telemetry.md`, and update
  `_Spec/Crabs/ConformanceTargets.md`; reconcile BSequences/Slots/Expressions/
  GroupAutomata/ChineseRoomObjects.
- **1B** math, tables and wire specs: ExtendedTypes, Numbers, Clock, Strings,
  TypeAliases, MapTypes/*, the RPCProtocol scope split + verified CRC-32 appendix,
  Encryption annex, QoS, CongestionControlTable.
- **1C** peripheral docs + hygiene gate: Addressing/*, DNS, Overview/Terminology,
  Protocol/README, empty stubs; front-matter `Status:` on every file; automated checks
  (zero code files touched, canonical table matches the header, no broken relative
  links, `Tools/ip_sweep.py` exit 0 on `_Spec/**` and on this file).

### Stage 2A — zero-behavior hygiene (comments only)

- `_ConfigHeader.h:298`: `_FPD` comment `15` -> `12`.
- `_ConfigHeader.h:621-622`: swap the `AErrorParamErrorenous` / `AErrorParamInvalid`
  comment numbers 34/35 (enum order is correct; only the comments are swapped).
- `AType.hpp:629`: fix the duplicated `//< 4` comment (entry is index 8).
- `_Release.h:112`: delete the stale `#define _RReturn(value) return;` (see preflight 3).

### Stage 2B — type-value / ABI changes (do not land without full re-verification)

Each item below changes a value or a symbol that other code can observe. Land only as
one reviewed patch with a clean-first Release **and** Debug rebuild of ASCIICrabs plus
iGeek, and re-run iGeek (305 PASS / 0 FAIL) and the per-world seam binary.

- **EB width**: `EBES 3 -> 1` + recompute `ATypeESBase`; re-audit `_STA/_STB/_STC`,
  the `_CNS_ST*` constants and every `TypeOf`/`Stringf` switch. If serialized ES codes
  must not move, keep `EBES` and document the 2-bit EB + b13 overlap in `Types.md`
  instead of "fixing" it.
- `_ConfigFooter.h:238`: `TMS` `IUD -> ISD`; drop the stale "(4,8 bytes)" comment.
- `AType.hpp:509`: `TATypePODs` labels `TMD/TME -> SSD/SSE`, `EPa..EPl -> PCa..PCl`
  (display-only, but seam output strings change).
- `_ConfigHeader.h`: `AErrorYourMomUnderflow/Overflow -> AErrorReserved23/31` with
  enum indices 0..42 preserved; `AErrorInvalidenquiry` casing only if ABI-safe.

### Status banners

Mark aspirational specs `Status: Draft - Not Implemented in Core` (RPCProtocol.md,
Encryption.md, ExtendedTypes.md, GenericHandshake.md, Addressing/*, DNS/*) and move
`RPCProtocol.md` sections 12/13/15/19 + Encryption.md into a CrabsTK/Transport annex.

### Relationship to prior gaps (2026-10-07)

- Gap 1 (TRoom does not instantiate): now on the iGeek v1.0 quarantine list — TRoom
  inheritance and TDoor/TWall/TRoom constructors are skeletons; Environments compose
  (own) a Floor/TRoom and do not inherit. `CrabsReset()` is a stub.
- Gap 2 (tensor): deferred to CrabsTK/iGeek (`Tensor.h` already lives in iGeek); not an
  ASCIICrabs primitive under the "core is abstract" rule.
- Gap 3 (RNG): resolved by `PRNGState` (one word, `PRNGSeed(s, base, 0) == base`
  identity invariant); `<random>` / Mersenne Twister banned from stepping loops.
- Gap 4 (bf16): still deferred, no blocker.
- Gap 5 (ROut float `<<`): still open, separate from this lock (wide-char ROut CHB/CHC
  is on the quarantine list).

### Boundaries

- No agent git writes. Read-only `git log` / `git grep` inspection only; exact commands
  go to the Captain and master-agent.
- No private research tokens, internal agent names or design-draft prose in tracked
  files. This file is tracked and scanned — re-run `Tools/ip_sweep.py` on it after any
  edit.
- Seam IDs may be renumbered by the generator before v1.0; they become a versioned ABI at
  the first public tag, and downstream ladders start above `max(CRABS*)`.
