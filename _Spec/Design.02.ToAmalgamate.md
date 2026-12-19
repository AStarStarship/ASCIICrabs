Combine both of these into one spec.

# ASCIICrabs Design

Version: .02 — Draft 2

Date: 2026-12-13

Repository: `[https://github.com/AStarStarship/ASCIICrabs](https://github.com/AStarStarship/ASCIICrabs)`

Status: second draft — design reference, not a normative specification. Where this document disagrees with the code or the `_Spec/` RFCs, the code and RFCs govern.

---

## Changelog (Draft 1 → Draft 2)

1. **§4.4 (`_CrabsExport`)** — Documented the shared-library symbol visibility macro added to `_ConfigHeader.h` (`_CrabsBuildShared` on Windows, `visibility("default")` elsewhere; verified under `-fvisibility=hidden`).
2. **§4.3 (`BOL` vs. `IUA` ABI note)** — Made the 4-byte `BOL` width explicit for downstream dense-buffer and FFI consumers that require 1-byte flags (`IUA`).
3. **§5.2 (POD encoding rule)** — Documented the `(size_code << 2) | kind` bit pattern and noted the `SSD`/`SSE` vs. `TATypePODs` (`TMD`/`TME`) label drift.
4. **§8.2 (`Op` struct fix)** — Fixed the `const DTB *in, *out;` declaration typo and clarified how `CrabsStack()` aliases `&crabs->root`.
5. **§9.3 & §9.6 (Uniprinter invariants)** — Recorded the Puff `IUC`-widening rule (avoiding partial-register stalls) and the `ROut::Print(CHA)` leaf invariant (`fputc`, preventing `operator<<` mutual recursion).
6. **§10.6 (Deterministic PRNG & Supporting Modules)** — Added full coverage of the new seam-19 `PRNGState` / SplitMix64 API (`Random.h`), plus concise contracts for `Math` (including measured `Log_e` precision), `Clock`, `File`, `BigInt`, `Password`, `Regex`, `Occlusion`, and `Interrupts`.
7. **§11 (New: Downstream Consumer Contract)** — Added an explicit Stable vs. Quarantined surface table for `CrabsTK` and `iGeek` so downstream stacks build only on verified seams.
8. **§12 & §14 (Seam YAML parity & Release dispatch)** — Recorded the synced 24-seam `_Seams.yaml` (`_CrabsPassword = 23`, `_CrabsRelease = 24`, verified `AGREE: 24 seams`), the stale-`.o` single-TU CMake pitfall, deterministic FP build flags, and the `Release(args)` vs. `TTestTree` execution gap.
9. **§15 (Open Issues)** — Expanded with `Prng.h` header separation, `Release` dispatch audit, `Math.hxx` `Log_e` accuracy, `_Release.h` `_RReturn` redefinition warning, and `_ConfigHeader.h` error-comment drift.

---

## 1. What Crabs Is

ASCIICrabs is the dependency-free base of the AStarship native software stack. It delivers three subsystems and one verification discipline:

1. **The ASCII Data Type system** — a 16-bit runtime type word and a family of contiguous-memory data structures (`TArray`, `TStack`, `TList`, `TMap`, `TTable`, `TDic`, `TBook`, `TLoom`, `TMatrix`) that replace the C++ Standard Library containers.
2. **The Crabs machine** — the Chinese Room Abstract Stack (CRABS) interpreter, a single-threaded, data-driven abstract stack machine that executes SCRIPT expressions over ASCII Data Types.
3. **The Uniprinter** — a template printer/scanner layer featuring the Puff integer-to-string algorithm and an in-tree Ryu floating-point formatter.
4. **Seam testing** — every subsystem is gated behind a numbered seam and verified in topological order. A build at seam `N` compiles seams `1..N` and enforces strict upward-only dependencies.

Positioning in the stack:

```
  iGeek            contiguous data-driven RL gym, simulations, apps
    ^
  CrabsTK          concrete Chinese Room toolkit: web, Exo vector graphics,
    ^              plots, data records, IPC, identity, devices
  ASCIICrabs       ASCII Data Types, Crabs machine, Uniprinter, PRNG, seams
    ^              (this repository: no OS runtime, no hardware, no third-party deps)
  C++23 compiler

```

The machine takes John Searle's Chinese Room thought experiment literally as a software architecture: **Walls** supply contiguous memory blocks, **Doors** expose operations and communication channels, **Slots** carry ring-buffered messages, and an agent inside executes **Operations** (`Star`). The initial fixed Wall is the **Floor**. There is no separate simulator or global runtime object—the Room *is* the state.

The wire and machine protocol is **SCRIPT** (*Serial Chinese Room, Interprocess, and Telemetry*), specified across `_Spec/` (Data, Addressing, DNS, Crabs, and RPC Protocol). This document explains how the C++ implementation is structured, what is verified today, and which contracts downstream repos can rely on.

---

## 2. Design Axioms

These constraints shaped the codebase. Resolve ambiguous design decisions in favor of the axioms.

* **A1. Dependency-free.** Only C++23 and in-house AStarship code may be linked. No package managers, no vendored dependencies, no network access required to build. C/C++ standard headers are restricted to narrow leaf boundaries: `<cstdint>`-style fixed widths in `_ConfigHeader.h`, `<cstdio>` (`fputc`) in `ROut`, `<random>`/`<cstdlib>`/`<cmath>` above `namespace _` in `Random.h` (tracked for isolation in §15), libm wrappers in `Math`, and OS file shims (`fopen`/`dirent`) in `File.h`. Ryu is an in-tree port of Ulf Adams' algorithm mapped onto ASCII Data Types.
* **A2. One memory model.** Every dynamically sized object is one contiguous, word-aligned block with a size header at offset `0` and payload immediately after. No side tables, no pointer graphs, no hidden background allocator.
* **A3. Types are runtime data.** A 16-bit ASCII type word travels alongside values on the wire (`BSeq`), in heterogeneous containers (`TList`, `TDic`), and inside `ATypeValue`. Type metadata is not erased at compile time.
* **A4. Errors are values, not control flow.** Exceptions are banned in core code (the opt-in `RoomCrashException` in `Interrupts.h` is compiled out unless `_CrabsUsingInterrupts` is defined). Errors are encoded as low pointer-sized integers tested via `IsError()`.
* **A5. One translation unit per executable.** Each executable compiles a single `.cpp` that includes the active library slice. Unity compilation is the default architecture, keeping macro state, seam visibility, and `namespace _` uniform.
* **A6. Seams, not stubs.** Every subsystem owns a numbered seam in `_Seams/_Seams.yaml` and a corresponding test unit. Lower seams cannot see higher symbols.
* **A7. Measure the machine.** Hot structures carry `alignas(ACPUCacheLineSize)`, integer formatting avoids division loops via LUTs and shift thresholds, and inter-room transport uses lock-free SPSC rings. Performance claims are tied to concrete algorithms and measured binaries.
* **A8. ASCII naming discipline (Chimera+).** Three-letter uppercase width codes (`IUA`, `ISC`, `FPC`, `DTB`), `T` prefix strictly for templates, immutable members `UpperCamelCase`, mutable members `lower_snake_case`, macros `_UpperCamelCase`.

---

## 3. Architecture at a Glance

```
            +----------------------------------------------------+
            |  _Spec/  RFC: Types, Addressing, Protocol, Crabs   |
            +----------------------------------------------------+
                              ^ implements
  +---------------------------+------------------------------------+
  |  Crabs machine    Crabs, Operand/Op, BIn/BOut, Room/Door/Slot  |
  +----------------------------------------------------------------+
  |  Serialization    B-Seq (BSQ), BOutWrite, BInRead, Varint      |
  +----------------------------------------------------------------+
  |  Uniprinter       TPrint, Puff, Ryu, Stringf, ROut/RIn         |
  +----------------------------------------------------------------+
  |  Containers       Array, Stack, Matrix, Loom, List, Map,       |
  |                   Book, Table, Dic, Set, Homotuples, String    |
  +----------------------------------------------------------------+
  |  Utilities        Clock, Math, Random/PRNG, Regex, File,       |
  |                   BigInt, Password, Hash, Occlusion, Promise   |
  +----------------------------------------------------------------+
  |  Type metadata    AType.h / AType.hpp / AType.hxx              |
  +----------------------------------------------------------------+
  |  Config & ABI     _ConfigHeader -> _ConfigDefault -> Footer    |
  +----------------------------------------------------------------+
                              ^
  +---------------------------+------------------------------------+
  |  Seams            01.Core ... 24.Release (TTestTree / Release) |
  +----------------------------------------------------------------+

```

### 3.1 Module File Format

Each module splits cleanly across up to three files:

| Extension | Role |
| --- | --- |
| `.h` | Declarations: structs, enums, prototypes, inline leaf helpers. |
| `.hpp` | Template definitions and header-visible generic implementations. |
| `.hxx` | Implementation included once by the single translation unit (`_Package.hxx`). |

Every source file opens with `// Copyright AStarship [https://astarship.net](https://astarship.net).` and one blank line, uses its own include guard (`_Crabs<Name><Ext>`—a `.hpp` never reuses its sibling `.hxx` guard), and opens `namespace _`. Any `namespace _` opened inside a `#if _Seam >= ...` block must close inside the same block.

---

## 4. Configuration, Platform & ABI Layer

`<_Config.h>` is the single platform seam, composed in three ordered stages:

1. **`_ConfigHeader.h`** — platform/CPU detection, fixed-width primitive typedefs, ASCII POD type enum, `ASCIIError` enum, `_NilP`, and portability macros (`_CrabsExport`).
2. **`_ConfigDefault.h`** — overridable build defaults (room size, string encoding, native float, boolean width). Seam configurations (`_Seams/_Config.h`) inject `#define _Seam ...` **between** `_ConfigHeader.h` and `_ConfigDefault.h` so the active seam is known before derived types expand.
3. **`_ConfigFooter.h`** — derived aliases (`CHR`/`CHD`, word-sized integers, `ACRBytes`, `AFloorSize`), 128-bit integer definitions, and hash prime seeds (`_PrimeLargestIUB`/`IUC`/`IUD`).

### 4.1 Platform Detection

| Macro | Meaning |
| --- | --- |
| `_Platform` | `_PLATFORM_NONE` (bare metal) through Linux, Windows, macOS, Android, Emscripten, WASM, FreeRTOS. |
| `_CPU` | `_CPU_X86` through `_CPU_ARM64` (32/64-bit variants). |
| `_CPUSize` | 16/32/64-bit word width derived from `__SIZEOF_POINTER__`. |
| `_CPUBytesLog2` | `log2` of pointer byte width, used for word-alignment shifts. |
| `_CPUEndian` | Little/big endianness; wire encoders emit bytes explicitly so host endianness does not leak onto the wire. |
| `_CPUCacheLineSize` | Defaults to `64` (`ACPUCacheLineSize`); used for `alignas()` on hot structs and minimum socket sizing. |

### 4.2 Key Defaults

| Constant | Default | Meaning |
| --- | --- | --- |
| `_CrabsRoomBytes` (`ACRBytes`) | `1 << 20` (1 MiB) | Static room allocated by `StdCrabs()`. |
| `_CrabsFloorSize` (`AFloorSize`) | `1024` (`TRoom::FloorSize = 2048`) | Default floor block size in bytes. |
| `_CrabsStackCountMaxDefault` | `32` / `16` (width-dependent) | Default operand stack depth. |
| `SlotBytesMin` | `32` (`_CrabsSlotSizeMin` = 1 cache line) | Minimum ring socket size. |
| `_CrabsBufferSizeRX/TX` | `32767` | `BIn`/`BOut` ring buffer ceilings. |
| `CrabsParamsMax` / `BSQMax` | `420` (macro `_CrabsParamsMax = 32767`) | Maximum BSQ parameter count tested by the scanner. |
| `_LargestSTR` | `_StringTypeA` (UTF-8) | Native string encoding. |
| `_FPNative` | `FPD` (`double`) | Native floating-point type. |
| `_BOLSize` | `4` | Storage width of `BOL` in bytes. |

### 4.3 Primitive Aliases & Width Contracts

| Code | Underlying Type | Width / Notes |
| --- | --- | --- |
| `CHA` / `CHB` / `CHC` | `char8` / `char16` / `char32` | 1 / 2 / 4-byte Unicode code units. |
| `CHR` / `CHD` | `CHA` / `CHC` | Regular / double char selected by `_LargestSTR`. |
| `CHL` / `CHN` | `CHA`/`CHC` / `wchar_t` | Largest char / native wide char. |
| `ISA`..`IUD` | `int8`..`uint64` | Signed (`IS*`) and unsigned (`IU*`) widths A=1, B=2, C=4, D=8 bytes. |
| `ISE` / `IUE` | `__int128` or struct fallback | 16-byte signed/unsigned integers. |
| `ISN` / `IUN` | `int` / `unsigned int` | Native integer. |
| `ISW` / `IUW` / `ISX` | `intptr_t` / `uintptr_t` | CPU-word integers; container size headers and PRNG slots align to word width. |
| `FPC` / `FPD` / `FPE` | `float` / `double` / `long double` | 4 / 8 / 16-byte IEEE-754 floats (software struct fallback if no FPU). |
| `BOL` | `int` | **4 bytes** (`_BOLSize = 4`). Deliberately wider than `bool`. |
| `ERC` | `ISW` | Error code width. |
| `DTW` / `DTB` / `DTC` / `DTD` | `IUW` / `IUB` / `IUC` / `IUD` | ASCII Data Type words of word / 2 / 4 / 8-byte width. |
| `TMC` / `TMD` / `TMS` / `TME` | `IUC` / `ISD` / `IUD` | 32-bit and 64-bit timestamps. |

> **ABI Warning (`BOL` vs. `IUA`):** Because `BOL` is 4 bytes, downstream dense Structure-of-Arrays (SoA) buffers or zero-copy FFI/DLPack tensors that expect 1-byte boolean flags **must use `IUA` (`0` or `1`)**, reserving `BOL` for C++ predicate returns outside packed byte buffers.

### 4.4 Shared-Library Export Macro (`_CrabsExport`)

`_ConfigHeader.h` defines `_CrabsExport` (guarded by `#ifndef _CrabsExport`) so downstream C ABIs (`iGeek`, `CrabsTK`) can compile shared objects under `-fvisibility=hidden` without inventing per-repo visibility boilerplate:

* **Windows (`_WIN32`):** Expands to `__declspec(dllexport)` when `_CrabsBuildShared` is defined, otherwise `__declspec(dllimport)`.
* **POSIX (GCC/Clang):** Expands to `__attribute__((visibility("default")))`.

Verified via a shared-object stub compiled with `-shared -fPIC -fvisibility=hidden`: symbols annotated with `_CrabsExport` export in `nm -D --defined-only`, while unannotated internal symbols stay hidden.

---

## 5. The ASCII Data Type System

### 5.1 The 16-Bit Type Word

Every runtime type descriptor packs into a 16-bit word (`DTB`, documented in `TPrintAType` and `_ConfigHeader.h`):

```
 b15   b14:b13   b12:b9   b8:b7   b6:b5   b4:b0
+-----+---------+--------+-------+-------+-------+
| CNS |   MD    |   MT   |  SW   |  VT   |  POD  |
+-----+---------+--------+-------+-------+-------+
  ^       ^        ^        ^       ^       ^
  |       |        |        |       |       +-- POD 0..31: primitive/logical type
  |       |        |        |       +---------- VT: vector kind (VHT/ARY/SCK/MTX)
  |       |        |        +------------------ SW: size width of the element/header
  |       |        +--------------------------- MT: map/container class
  |       +------------------------------------ MD: modifier (plain/pointer/index/user)
  +-------------------------------------------- CNS: const flag

```

| Field | Bits | Enum | Meaning |
| --- | --- | --- | --- |
| `POD` | `b4:b0` | `ATypePODBits = 5` | 32 POD types (`0..31`). |
| `VT` | `b6:b5` | `ATypeVTBit0 = 5` | `_VHT` homotuple, `_ARY` array, `_SCK` socket, `_MTX` matrix. |
| `SW` | `b8:b7` | `ATypeSWBit0 = 7` | Size-width code `_1Byte`..`_4Byte` (`A`–`D`). |
| `MT` | `b12:b9` | `ATypeMTBit0 = 9` | Map/container type (`MAC`/`MAD` implemented; extended classes in RFC). |
| `MD` | `b14:b13` | `ATypeMDBit0 = 13` | `_Unmodified`, `_Pointer`, `_CrabsIndex`, `_UserDefined`. |
| `CNS` | `b15` | `ATypeCNSBit = 15` | Constant qualifier. |

`ATypeEBBit0 = 12` marks the extended-block bit, overlapping the high bit of `MT`. This overlap is tracked for formal reconciliation in §15.

### 5.2 POD Types 0–31

The 32 POD codes mirror the 32 ASCII C0 control codes and follow a regular bit rule for types `1..19`: `POD = (size_code << 2) | kind`, where `kind` is `00` (float), `01` (unsigned int), `10` (signed int), `11` (character / subsecond ID), and `size_code` is `0..4` (1, 2, 4, 8, 16 bytes):

| # | Code | Meaning | # | Code | Meaning |
| --- | --- | --- | --- | --- | --- |
| 0 | `NIL` | Nil / unfilled sentinel | 16 | `FPE` | 128-bit float |
| 1 | `IUA` | 8-bit unsigned | 17 | `IUE` | 128-bit unsigned |
| 2 | `ISA` | 8-bit signed | 18 | `ISE` | 128-bit signed |
| 3 | `CHA` | 8-bit UTF-8 char | 19 | `SSE` | 128-bit Subsecond ID |
| 4 | `FPB` | 16-bit float | 20 | `PCa` | Plain Context `a` |
| 5 | `IUB` | 16-bit unsigned | 21 | `PCb` | Plain Context `b` |
| 6 | `ISB` | 16-bit signed | … | … | … |
| 7 | `CHB` | 16-bit UTF-16 char | 31 | `PCl` | Plain Context `l` |
| 8 | `FPC` | 32-bit float |  |  |  |
| 9 | `IUC` | 32-bit unsigned |  |  |  |
| 10 | `ISC` | 32-bit signed |  |  |  |
| 11 | `CHC` | 32-bit UTF-32 char |  |  |  |
| 12 | `FPD` | 64-bit float |  |  |  |
| 13 | `IUD` | 64-bit unsigned |  |  |  |
| 14 | `ISD` | 64-bit signed |  |  |  |
| 15 | `SSD` | 64-bit Subsecond ID |  |  |  |

`NIL` (`0`) serves as both the empty type and the wire completion sentinel: in RPC lists, zeroed type slots mean "in flight", while non-nil types signal transfer complete. Note: `TATypePODs` prints slots `15`/`19` as `TMD`/`TME` even though `_Spec/Data/Types.md` names them `SSD`/`SSE` and `_ConfigHeader.h` aliases `_TMD = _ISD` (`14`); see §15.

### 5.3 Vector Types & Homotuples

| `VT` | Code | Meaning |
| --- | --- | --- |
| `0b00` | `VHT` | Vector of homotuples (1–4 contiguous elements of one POD; arity encoded in `SW`). |
| `0b01` | `ARY` | Contiguous array (`TArray`). |
| `0b10` | `SCK` | Ring-buffer socket (`Slot`). |
| `0b11` | `MTX` | Multi-dimensional matrix (`TMatrix`). |

`Homotuples.h` declares 57 fixed POD vector types (19 PODs × arities 2, 3, 4: `ISC2`, `FPC2`, `FPC4`, `IUC4`, …) plus `THomoT<T, N>`. Illegal size combinations (such as a 1-byte array of 2-byte elements) are repurposed as homotuple encodings, so callers should query `ATypeIsPOD` / `ATypeSizeOfPOD` rather than masking bits directly.

### 5.4 Map Types & Wire Decomposition

The 4-bit `MT` field tags mapped container classes. While `_Spec/Data/MapTypes/README.md` enumerates Object, Array, Stack, Matrix, B-Sequence, B-Stream, List, Loom, Book, Dictionary, and Map, the compiled `TATypeMaps` table in `AType.hpp` currently names only `MAC` (`0`) and `MAD` (`1`), marking the rest reserved/invalid.

Because a single byte cannot carry both a composite container class and its nested key/value/size types, composite map types cross the RPC wire in the decomposed 3-byte (22-bit, big-endian) format from `_Spec/Protocol/RPCProtocol.md` §5.2:

```
[MapKind:2][KeyType:5][ValueType:5][SizeType:5][DataType:5]

```

### 5.5 Modifiers (`MD`) and Const (`CNS`)

| `MD` | Enum | Meaning |
| --- | --- | --- |
| `0` | `_Unmodified` | Value stored inline. |
| `1` | `_Pointer` | Value is a memory pointer to the datum. |
| `2` | `_CrabsIndex` | Value is an offset into the Crabs stack / `TList`. |
| `3` | `_UserDefined` | Implementation-defined / context modifier. |

Bit 15 (`CNS`) carries `const`. Together, `MD` + `CNS` represent `const CHA*` or `const Op*` at runtime inside B-Sequences and `ATypeValue`.

### 5.6 Plain Context Types (`PCa`–`PCl`)

Types `20..31` are implementation-defined slots remapped dynamically via a 64-bit context word (`ctxt` in `Crabs`): 12 five-bit fields (`PCa` in `b4:b0` through `PCl` in `b59:b55`, decoded by `ATypeRemapEP`). Setting `ctxt = 0` disables remapping (`NIL`). `ACTXFrame` provides a cache-line-aligned global room context holding an `ACTXHandler`, epoch, and scratchpad.

The `_Spec/Data/Types.md` RFC also proposes repurposing slots `20..31` as **Global Arbitrary-Width POD Types** (`GWA`–`GWL`). Today the compiled code implements Plain Context remapping only; `GWA`–`GWL` remain spec-level.

### 5.7 Extended Types & Void Values

Above the 32 PODs, the RFC defines **EM** (Extended Mappable, `0..511`: `WLD`, `PTC`/`PTD`, `OBA`–`OBD`, `BSA`–`BSD`, `TB0`–`TB3`, `BO0`–`BO8`, `DI0`–`DI5`, `LS0`–`LS2`) and **ES** (Extended Standard, `512..8191`, plus `EB` extended blocks `_EBCIX`, `_EBES`, `_EBI1K`). Today `BOutWrite` and the scanner handle PODs, strings, and arrays directly; extended blocks are reserved.

Two conflicting inline-value designs exist in the RFCs: `_Spec/Data/Numbers.md` specifies 13-bit void values (`FPd`/`CHd`/`ISd` via `MOD` bits), whereas `_Spec/Crabs/ASCIIListChineseRoom.md` calls for 12-bit inline values. Neither should be hardened in downstream code until reconciled (§15).

### 5.8 Type Helpers & `ATypeValue`

`AType.h/.hpp/.hxx` provide the compile-time and runtime type API:

* **Constexpr builders:** `CATypePOD<T>()`, `CATypeIS<T>()`, `CATypeIU<T>()`, `CATypeFP<T>()`, `CATypeVector<T, N>()`, `CATypeMap<T>()`, `ATypePack(...)`, `CASizeCode<T>()`.
* **Predicates & layout:** `ATypeIsPOD`, `ATypeIsVarLength`, `ATypeIsCH`, `ATypeSizeOfPOD`, `ATypeAlignMask`, `TATypePtrUp`/`TATypePtrDown`.
* **Introspection tables:** `TATypePODs`, `TATypeVectors`, `TATypeMODs`, `TATypeMaps`, `TAErrors`.
* **Runtime value carrier:** `ATypeValue` holds `(type_, value_, vmsb_)`—two ALU words inline, storing a pointer for wider payloads—with explicit constructors per ASCII width type. `TATypeValue` (offset form) is preferred on x86_64 for two-word register returns.

---

## 6. Memory Model

### 6.1 `RAMFactory`

There is no global allocator singleton and no raw `new`/`delete` in public APIs. Allocation is parameterized by a single function pointer:

```cpp
typedef IUW* (*RAMFactory)(IUW* origin, ISW bytes);

```

| Call | Behavior |
| --- | --- |
| `ram(_NilP, n)` (`n` positive) | Allocate a contiguous block of `n` bytes. |
| `ram(_NilP, 0)` | Query: returns the backing heap factory pointer (allows stack objects to discover how to spill). |
| `ram(origin, bytes)` | Resize an existing block; preserves old block if growth fails. |
| `ram(origin, RAMFactoryDelete)` | Free the block (`RAMFactoryDelete = 0`). |

`ObjectFactoryStack` (no-op free on stack storage) and `ObjectFactoryHeap` (heap backing) are the two standard factories. Because every object carries its own factory, a DLL/shared library can allocate memory that an executable safely frees, and seam tests can inject fixed buffers to force deterministic OOM paths.

### 6.2 `Autoject`, `TBUF`, and `Autobuffer`

```cpp
struct Autoject {
  IUW* origin;        //< First word of the object (size header).
  RAMFactory ram;     //< Allocator/resizer/deleter function.
};

```

* **`TBUF<Size, T, ISZ, Class>`:** A word-aligned stack buffer with a size header at word `0`, layout-identical to a heap object.
* **`Autobuffer<T, ISZ, BUF, Class>`:** Small-buffer optimization pairing a `TBUF` with an `Autoject`. If the requested size fits inline, it uses `ObjectFactoryStack`; if it overflows, it spills to `ObjectFactoryHeap`. The factory stored in the `Autoject` always reflects where the memory actually came from—never the caller's hint—so stack memory is never passed to heap free.

### 6.3 Object Headers & Alignment

Every contiguous object places its authoritative size (in words or bytes, per container) in word `0`, followed immediately by word-aligned payload data (`origin + 1`). Never cache a redundant size member outside the header.

* Pointer rounding uses `AlignUp`, `ACPUBytesLog2`, and `ATypeAlignMask`.
* Hot runtime state (`Crabs`, `ACTXFrame`) carries `alignas(ACPUCacheLineSize)` (64 bytes) to prevent split cache-line loads and cross-core false sharing.

### 6.4 Contiguous Container Layouts

Canonical byte layouts (documented in `AType.hpp`):

```
Array   { total } [ element 0 ][ element 1 ] ...
Stack   { total, count } [ element 0 ] ...
Matrix  { bytes, elems, dimensions stack } [ ... ]
List    { bytes, top, map stack } [ values | types | offsets ]
Loom    { bytes, start, map } [ string data | offset map ]
Map     { total, count } [ sorted domain -> codomain offsets ]
Book    = TList with a TLoom of keys at index 0
Table   = TTable { bytes, stop, map } [ hash_map | keys_map | pile_map | sort_map | keys ]
Dic     = TList with a TTable of keys at index 0

```

* **Offset addressing:** Containers store integer offsets rather than internal pointers so blocks can relocate, copy, or cross IPC boundaries without pointer fixups.
* **Key-at-zero rule:** `TBook` and `TDic` store their key index at `TList` element `0`, preserving uniform tuple indexing for data elements.

### 6.5 Tombstone Deletion & the Fil-C Plan

`Delete(Autoject&)` tombstones word `0` (setting the size header to `0`) before invoking `ram(origin, RAMFactoryDelete)`. Any stale handle reading the header sees an empty zero-length object instead of allocator litter. This adopts the lightweight half of the Fil-C memory-safety design recorded in `__RefactorPlan.md`; full `{ptr, lower}` bounds pairs and free-singleton trapping remain planned rather than implemented.

### 6.6 Errors as Pointers

`IsError(ptr)` evaluates `IUW(ptr) < AErrorTotal`, where `AErrorTotal = AErrorImplementation = 42` (`43` enumerated codes, `0..42`). Because valid pointers are word-aligned well above `42`, any function returning `const Op*`, `void*`, or `Slot*` can return an error code directly with zero allocation and zero exception overhead. Human-readable diagnostics live in `TAErrors<CH>()` (32-character rows) via `ASCIIErrorSTA()`.

### 6.7 Ownership Rules

* Always test fallible pointer returns with `IsError()`, not `== _NilP` alone.
* Relocating a `TWall` or growing an `Autoject` invalidates raw pointers into the old block; rebind `Door`/`Slot` views after resize.
* `Crabs` never allocates internally: its Room, stack, sockets, and unpack buffers are caller-owned (or backed by the static 1 MiB `StdCrabs()` room).

---

## 7. Serialization: B-Sequences & Wire Framing

### 7.1 B-Sequences (`BSQ`)

A **B-Sequence** is a runtime-inspectable type array describing the exact layout of a byte stream—like a `printf`/`scanf` format string whose tokens are ASCII Data Type codes (`DTB`):

```
{ n,     p_1, ..., p_n }                 // POD / object parameter header
{ n + 1, STR, max_code_units, ... }      // Bounded string header
{ n + 1, ARx, element_type, count, ... } // Array header

```

Byte `0` holds the parameter count (capped at `BSQMax = CrabsParamsMax = 420`). Fewer observed parameters than declared leave trailing slots `NIL`; more observed parameters than declared trigger an error.

Compile-time BSQs are emitted as a single static ROM copy via variadic templates:

```cpp
template<const DTB... N>
constexpr const DTB* TTSQ() {
  static constexpr DTB Values[] = { DTB(sizeof...(N)), N... };
  return Values;
}

```

### 7.2 Writing (`BOutWrite`) & Reading (`BInRead`)

* **`BOutWrite(bout, params, args, pc_ctx)`:** Walks `params[1..n]`, writes each argument byte-by-byte in little-endian order (independent of host CPU endianness), folds every byte into a rolling hash (`HashIUB(byte, hash)`, seeded with `_PrimeLargestIUB`), and checks available ring capacity with `TSlotSpace` (handling the full-ring `stop == end` edge case). Any overflow or bad type returns an error `Op` via `BOutError` without advancing heads past valid data.
* **`BInRead(bin, params, args, pc_ctx)`:** Scans word-aligned ring payloads, recomputes the identical rolling `HashIUB`, verifies integrity in `BInStateVerifyingHash`, and populates `args`.

### 7.3 Varints, Strings & Hashing

* **Varints (`Varint.hpp`):** MSb continuation encoding (`7` payload bits + `1` continuation bit per byte; `VSCPack`/`VSCUnpack` for signed values). Used for RPC payload lengths and addresses.
* **Strings (`TString`, `TSRope`):** `TString` is a contiguous character `TStack` (total + count); `TSRope` adds a Unicode character count for UTF-8/UTF-16. `StringC` (`StrStr`, `StrChr`) replaces `<cstring>`.
* **Hashing (`Hash.hpp`):** `THashPrime` (FNV-style multiply-xor) drives both the `BOut`/`BIn` integrity check and `TTable`/`TDic` hash buckets. Cryptographic hashing lives separately in `Password.h` (SHA-256).

### 7.4 RPC Wire Framing (`_Spec/Protocol/RPCProtocol.md`)

On the wire, a BSQ payload wraps inside a 16-byte fixed header designed to share a single 64-byte cache line with leading payload bytes:

```
Offset  0..3 : magic (0xA7) | version (1) | frame_type (REQ/RESP) | flags
Offset  4..7 : request_id (32-bit multiplexing ID)
Offset  8..11: payload_length (VUC 32-bit unsigned varint)
Offset 12..15: crc_type (2B) | compression (1B) | reserved (1B)
Payload      : BSQ-encoded arguments (composite maps use 3-byte decomposed form)
Trailer      : CRC (2–4B) | trailer byte (1B)

```

---

## 8. The Crabs Machine & Chinese Room

### 8.1 The `Crabs` Struct & Memory Layout

`Crabs` (`Crabs.h`) is cache-line aligned (`alignas(ACPUCacheLineSize)`) and owns all interpreter state:

| Field Group | Members | Purpose |
| --- | --- | --- |
| Geometry | `socket_bytes`, `header_bytes` | Ring buffer layout past the header. |
| Operand stack | `stack_count`, `stack_total` | Active operand depth and capacity (min `8`). |
| Scan cursor | `type`, `bytes_left`, `params_left`, `num_states`, `current_char` | Active BSQ parsing state. |
| FSMs & integrity | `bin_state`, `bout_state`, `last_bin_state`, `last_byte`, `hash` | Scanner / writer state machines and rolling hash. |
| Timing & context | `epoch`, `timeout_us`, `last_time`, `ctxt` | Creation timestamp (`TMC`), stall timeout, Plain Context remap word. |
| Dispatch | `result`, `header`, `header_start`, `operand`, `root`, `args`, `slot` | Current `Op`, BSQ header, active/root `Operand`, unpack slot. |

Contiguous machine layout:

```
0x0 +-------------------------+
    |      Crabs struct       |   <- CrabsStack() begins at &crabs->root
    |-------------------------|
    |   Stack of Operand**    |   (header_bytes = sizeof(Crabs) + 2 * sizeof(void*) * stack_total)
    |-------------------------|
    |      TBIn  socket       |   (half of remaining buffer)
    |-------------------------|
    |      TBOut socket       |   (second half of remaining buffer)
    |-------------------------|
    |   Unpacked / args Slot  |
0xN +-------------------------+

```

`CrabsInit` partitions a caller-supplied buffer into equal `TBIn`/`TBOut` halves (`bin_bout_bytes = (buffer_bytes - header - stack) >> 1`). `StdCrabs()` provides a zero-config static 1 MiB (`ACRBytes`) room aligned via `PtrUp`.

### 8.2 `Operand`, `Op`, and `Star()`

```cpp
struct Op {
  const CHR* name;
  const DTB *in, *out;           //< BSQ header pointer OR function-index marker
  const CHR* description;
  CHR pop, close, default_op;    //< Control characters for stack pop/close/default
  const TBOut<ISC>* evaluation;  //< Evaluated expression output slot
};

class Operand {
 public:
  virtual const Op* Star(CHC index, Crabs* crabs) = 0;
};

```

* **Pointer discrimination:** `Op::in` is overloaded. Values at most `CrabsParamsMax` (`420`) are character-range markers created by `OpFirst('A')` / `OpLast('Z')`; values greater than `420` are real `const DTB*` BSQ header pointers. One `Op` descriptor can therefore cover an entire contiguous character range.
* **Group Automata algebra (`A = A * B`):** `A` is the state set, `B` is the input byte stream, and `Operand::Star(index, crabs)` evaluates one transition. Rooms, Doors, Libraries, and test fixtures all implement the same single-method vtable.

### 8.3 The Scanner State Machine (`CrabsScanBIn`)

`CrabsScanBIn` consumes `TBIn` one byte at a time across 13 `BInState` values (`Address`, `PackedArgs`, `PackedPOD`, `PackedUTF8`/`16`/`32`, `Varint`, `Obj`, `VerifyingHash`, `HandlingError`, `Disconnected`, `Ack`, `Locked`):

1. **No stream-supplied pointers:** The scanner never dereferences an address from the wire; every dispatch resolves through compiled `Operand::Star()` tables.
2. **Fail-closed error path:** Any invalid operand, hash mismatch, overflow, or `timeout_us` expiration calls `CrabsForceDisconnect`, recording the error and transitioning cleanly to `Disconnected` without corrupting sibling state.
3. **Handshake & control:** `CrabsRingBell` / `CrabsAckBack` implement link handshake; `CrabsEnterState` / `CrabsExitState` save and restore scanner state.

### 8.4 Lock-Free SPSC Rings (`Slot`, `TBIn`, `TBOut`)

```cpp
struct Slot {
  IUA* origin;  //< First byte of ring storage.
  IUA* start;   //< Consumer read head.
  IUA* stop;    //< Producer write head.
  IUA* end;     //< Exclusive end of ring storage.
};

```

`TBIn<ISZ>` (`{bytes, origin, volatile stop, read}`) and `TBOut<ISZ>` (`{bytes, volatile origin, stop, read}`) pair over one shared byte region via `BInAttach(bin, bout, buffer, buffer_bytes)`. Each side advances its own head and observes the peer's volatile mirror—yielding a lock-free single-producer/single-consumer pipe with zero mutexes and zero threads.

### 8.5 Chinese Room (`TRoom`, `Floor`, `TWall`, `TDoor`)

| Object | Header | Role |
| --- | --- | --- |
| `Slot` | `AType.h` | Raw ring-buffer channel. |
| `TDoor` | `Door.hpp` | Group of `Slot`s into a Room (`bytes_`, `scan_total_`, `begin_`, `TStack<Slot>* slots_`; min `128` bytes). |
| `TWall` | `Wall.hpp` | Contiguous word-aligned arena (`ctx_`, `is_dynamic_`, `list_`; min `512` bytes). |
| Floor | `TRoom` | Inline `TDic` (`FloorSize = 2048`, `FloorTupleMax = 16`, `FloorKeysSize = 512`) serving as Wall 0. |
| `TRoom` | `Room.hpp` | `Operand` subclass owning the inline Floor, up to `WallCountMax = 5` Walls, `CRState` (`Booting`/`Sleeping`/`Shutdown`), and the round-robin `Main()` loop. |

### 8.6 Round-Robin RPC & Promises

* **Single-threaded RPC ("JavaScript in C++"):** Two `TRoom`s exchange BSQ frames over opposing `BInAttach` SPSC rings (exercised with wraparound in `_Seams/17.Room.hxx`). Data types start at `NIL` (`0`); once all declared types are non-nil, the server parses atomically and dispatches `Star()`. No locks, no threads.
* **Promises (`Crabs.h`, `Promise.h`):** `CrabsCreatePromise`, `CrabsResolvePromise`, `CrabsRejectPromise`, `CrabsThenPromise`, and `CrabsCatchPromise` track `Pending` (`0`), `Fulfilled` (`1`), and `Rejected` (`2`) states inside a `Slot` so async continuations ride the same scanner path.

### 8.7 Honest Machine Status

* **Verified working:** `CrabsInit`, `CrabsScanBIn`, `Push`/`Pop`, `CrabsScanHeader`, `BInAttach`, `BOutWrite`, `BInRead`, rolling hash verification, `Slot` math, two-room SPSC ring exchange (seam 17), and Promise state helpers.
* **Skeleton / incomplete:** `CrabsReset()` is currently a stub returning `_NilP`; `TDoor`/`TWall`/`TRoom` constructors do not yet wire live rings end-to-end (seam 17 exercises raw rings directly); the `TList`/Door unification (`CrabsList.h/.hpp` vs. legacy `Operand*` stack) is in progress.

---

## 9. The Uniprinter

### 9.1 Printer Concept & `TPrint` Family

The Uniprinter (`Uniprinter.hpp`) is a template concept rather than an inheritance tree: **any type implementing `operator<<` is a Printer**. Free functions (`TPrint`, `TPrintHex`, `TPrintBinary`, `TPrintCenter`, `TPrintRight`, `TPrintLine`, `TPrintHeading`, `TPrintChars`, `TPrintIndent`, `TPrintAType`, `TPrintValue`, `TPrintATypeValue`, `TPrintAError`) dispatch uniformly across:

* **`TSPrinter<CHS, CHT, ISZ>`:** Fast bounded string-buffer printer (`start`/`stop` cursors, zero heap allocation).
* **`ROut`:** Console stdout printer reached via `_ROut` / `RefOut()`.

### 9.2 Puff Integer-to-String Algorithm (`Puff.h/.hpp/.hxx`)

Puff eliminates most division instructions from decimal integer formatting:

1. **2-digit & 4-digit LUTs:** `BinaryLUTDecimals()` (100 `IUB` pairs `"00"`..`"99"`) and `BinaryLUTDecimals4()` (10,000 `IUC` quads `"0000"`..`"9999"`).
2. **Shift-threshold digit counting:** `TSPrintUpTo8Digits` determines digit count using bit-shift comparisons (`>> 10`, `>> 14`, `>> 17`, `>> 20`) instead of a division loop.
3. **8-digit chunking & register discipline:** 64-bit unsigned values (`UI8DigitTotal = 20`) split into 8-digit chunks via `/ 10000` (compiled to reciprocal multiply). Intermediates explicitly widen to `IUC` rather than `IUB` to eliminate partial-register stalls (`shr dx, 2` + `movzx`, measured `3.3x` slower).
4. **Hot/cold split:** `TSPrintUnsignedUnchecked` handles buffers with `TUIntCharsMax<IU>` bytes free (`4`/`6`/`11`/`21` bytes); tight buffers fall back to `_PuffNoInline` (noinline + cold) so stack-frame setup stays off the hot path.

### 9.3 Floating Point: Ryu & Grisu2 (`Ryu.h/.hpp/.hxx`)

* **Ryu (`TRyuF2S` / `TRyuD2S`):** Shortest-round-trip IEEE-754 float/double conversion ported in-tree from Ulf Adams' C implementation (Apache-2.0 / Boost-1.0) onto ASCII Data Types. Guarantees exact, locale-independent float output (`1e-7` → `"1e-07"`), making it the recommended serializer for deterministic JSON receipts and telemetry in downstream repos.
* **Grisu2-style tables (`Puff.hpp`):** `TDecimalFloat`, `IEEE754Pow10`, and `Pow10IntegralLUT` support fixed-format decimal conversion.

### 9.4 `Stringf` Formatters & Console I/O (`ROut`, `RIn`)

`Stringf.h/.hpp` replace `printf` with composable value objects streamed through `operator<<`: `Valuef`, `Hexf`, `Binaryf`, `Centerf`, `Rightf`, `Linef`, `Repeatf`, `Headingf`, `Indentf`, `Sizef`, `Charsf`, `ATypef`, `AValuef`, `AErrorf`, plus `SPrint`/`SScan` scanners.

* **Critical `ROut` leaf invariant:** `ROut::Print(CHA)` is the terminal leaf calling `fputc(item, stdout)`. Never route `Print()` back through `_ROut << item`—mutual recursion causes silent stack overflows caught only under AddressSanitizer (§14).
* **Unicode note:** `TSPrinter` is width-generic over `CHA`/`CHB`/`CHC`; console output (`ROut`) currently emits the low byte only (exact for UTF-8 `CHA`, lossy for `CHB`/`CHC`).

---

## 10. Containers & Supporting Modules

### 10.1–10.5 Contiguous Containers

* **`TArray<T, ISZ>` / `TStack<T, ISZ, ISY>` / `TMatrix`:** Homogeneous length-prefixed blocks; `ArrayCopy`, `ArrayFill` (word-at-a-time `FillWord`), `ArrayShiftUp`, and `ArrayShiftDown` replace `<cstring>` memory primitives.
* **`TLoom` / `TList`:** Variable-length string tables (`TLoom`) and heterogeneous `(offset, type)` tuple stacks (`TList`).
* **`TMap` / `TBook` / `TTable` / `TDic` / `Set`:** Sparse sorted maps (`TMap`), Loom-keyed lists (`TBook`), dense open-pile hash tables (`TTable` with sorted-hash integrity check `TTableHashesVerify`), O(1) keyed heterogeneous dictionaries (`TDic`), and POD sets (`Set`).
* **`TString` / `TSRope` / `Homotuples`:** Bounded character stacks and 57 POD vector types (`FPC2`, `ISC4`, etc.).

### 10.6 Deterministic PRNG & Leaf Utilities

| Module | Seam | Design & Verified Constraints |
| --- | --- | --- |
| **`Random.h` (`PRNGState`)** | 19 | **Added in Draft 2:** Deterministic, per-instance SplitMix64 PRNG in `namespace _` shared across `ASCIICrabs`, `CrabsTK`, and `iGeek`: `struct PRNGState { IUD state; };` with `static_assert(sizeof(PRNGState) == sizeof(ISX))` (exact 1-word slab slot). `PRNGSeed(s, base, env) = base ^ (env * 0x9E3779B97F4A7C15ULL)` satisfies the **`env == 0` identity invariant** (`PRNGSeed(s, derived, 0)` reproduces slot `k` of a batch verbatim for batch-invariance testing). Provides `PRNGNext`, unbiased rejection-sampled `PRNGRange(s, lo, hi)`, and `PRNGFloats(s, out, n)` in `[0, 1)`. Legacy `<random>` Mersenne Twister wrappers also reside in `Random.h` (must stay above `namespace _` to prevent `_::std` poisoning; banned in deterministic stepping loops). |
| **`Math.h/.hxx`** | 18 | In-house/libm `FPD` kernels (`Sine`, `Cosine`, `LogTen`, `Log_e`, `SquareRoot`, `Pow`, `ArcTangent2`) with single-narrowing `FPC` overloads. **Measured precision note:** `Log_e` range-reduces into `m` in `[1, 2)` using an alternating series in `u = m - 1`, leaving ~`8e-4` error near `m = 2` (measured `LogTen(1000) = 3.000824613`). Held open intentionally because changing it shifts `Pow` and `BigInt` numerics (§15). |
| **`Clock`** | 5 | `TMC`/`TMD`/`TMS`/`TMT` timestamps, `SSD`/`SSE` subsecond IDs (34-bit seconds, 1970 epoch), and calendar extraction templates. |
| **`BigInt`** | 4 | `ISQ`/`IUQ` arbitrary-precision integers in base `10^9` (30 bits/digit), stored contiguously via `Autoject`. |
| **`Password`** | 23 | In-house SHA-256 (`TPasswordSha256`), key derivation, hex formatting, and constant-time equality (`TPasswordConstantTimeEquals`). |
| **`Regex`** | 9 | Bounded AST matcher (`1024` nodes, `32` capture groups, `256`-byte pattern cap; free-function API + `TRegex` POD). |
| **`File`** | 20 | POSIX/`_WIN32` OS I/O shim (`fopen`/`fread`/`fwrite`, `TINYDIR` directory iteration). |
| **`Occlusion`** | — | Headless Amanatides–Woo DDA line-of-sight visibility grid (`OcclusionMap`) over caller-owned buffers (zero heap). |
| **`Interrupts`** | 16 | Optional `RoomCrashException` (`std::exception`), compiled out unless `_CrabsUsingInterrupts` is defined. |
| **Other** | — | `Address` (`PackAddress`, `TAddress` constexpr ROM addresses), `Args` (`a`–`z` arg map), `Library` (Book-backed `Operand`), `Mirror` (debug `Door`), `Language` (Unicode ranges), `MorseCode` (LED debug). |

---

## 11. Downstream Consumer Contract (`CrabsTK` & `iGeek`)

Downstream repositories depend directly on `ASCIICrabs` headers and seam numbering. This table defines the boundary between **verified stable primitives** and **quarantined surfaces**.

### 11.1 Safe to Build On Today

* **Config & ABI:** `_Config.h` chain, fixed-width aliases (`IUA`, `ISC`, `IUD`, `ISZ`, `FPC`, `FPD`, `CHA`, `DTB`, `BOL`), `_NilP`, `_CrabsExport`, `IsError()` / `ASCIIError`.
* **Types:** 16-bit `DTB` POD words (`_FPC`, `_IUA`, `_ISC`, `_FPD`), `ATypeSizeOfPOD`, `ATypeAlignMask`, `Homotuples`, `ATypeValue`.
* **Memory & Containers:** `Autoject`, `RAMFactory`, `TBUF`, `Autobuffer`, `ArrayCopy`/`ArrayFill`, `TArray`, `TStack`, `TList`, `TTable`, `TDic`.
* **Formatting & Serialization:** `TSPrinter`, `Puff`, `Ryu` (`TRyuF2S`/`TRyuD2S` for exact deterministic JSON/receipts), `Stringf`, `ROut` (UTF-8 `CHA`), `Slot`, `TBIn`/`TBOut`, `BInAttach`, `TTSQ`/`BOutWrite`/`BInRead`.
* **Deterministic PRNG:** `PRNGState`, `PRNGSeed`, `PRNGNext`, `PRNGRange`, `PRNGFloats` (verified `sizeof(PRNGState) == sizeof(ISX)`).
* **Seam Base Offset:** Downstream seam ladders start above `max(CRABS*)` (`24`). Keeping `_Seams/_Seams.yaml` synced with `_Seams.cpp` is mandatory so downstream offsets never shift.

### 11.2 Quarantined (Do Not Depend On Yet)

* `TRoom` inheritance and `TDoor`/`TWall`/`TRoom` constructors (skeletons—downstream environments like `iGeek::Environment` stay standalone).
* `CrabsReset()` (stub returning `_NilP`).
* Unreconciled 12-bit inline vs. 13-bit void encodings, `GWA`–`GWL`, and `TATypeMaps` beyond `MAC`/`MAD`.
* Legacy `<random>` Mersenne Twister wrappers in `Random.h` inside deterministic simulation loops.
* `Interrupts.h` (`RoomCrashException`) and wide-char console output (`CHB`/`CHC` to `ROut`).
* Protocol specs without core implementations (`UIP` 96-bit routing, `LDNSA` DNS, encryption envelopes).

---

## 12. Test Architecture: Seams

### 12.1 The 24-Seam Ladder

Seam numbers are topological; seam `N` may only depend on `1..N-1`. `_Seams/_Seams.yaml` and `_Seams/_Seams.cpp` are verified in lockstep (`AGREE: 24 seams`):

| # | Seam | Module | # | Seam | Module |
| --- | --- | --- | --- | --- | --- |
| 1 | `_CrabsCore` | Types, config, errors | 13 | `_CrabsMap` | `TMap` |
| 2 | `_CrabsIToS` | Puff integer→string | 14 | `_CrabsTable` | `TTable`, hashing |
| 3 | `_CrabsFToS` | Ryu / Grisu2 float→string | 15 | `_CrabsDictionary` | `TDic` |
| 4 | `_CrabsUniprinter` | Printer, formatters, BigInt | 16 | `_CrabsOp` | `Op`/`Operand`, `BIn`/`BOut` |
| 5 | `_CrabsClock` | Timestamps, calendar | 17 | `_CrabsRoom` | `Room`/`Door`, SPSC RPC |
| 6 | `_CrabsArray` | `TArray`, `ArrayCopy` | 18 | `_CrabsMathCore` | Math kernels |
| 7 | `_CrabsStack` | `TStack` | 19 | `_CrabsRandom` | `PRNGState` / Random |
| 8 | `_CrabsString` | `TString`, `SScan` | 20 | `_CrabsFile` | OS file shim |
| 9 | `_CrabsRegEx` | AST regex | 21 | `_CrabsPromise` | Promises |
| 10 | `_CrabsLoom` | `TLoom` | 22 | `_CrabsScript` | SCRIPT integration |
| 11 | `_CrabsList` | `TList`, `BSeq` | 23 | `_CrabsPassword` | SHA-256 password |
| 12 | `_CrabsBook` | `TBook`, `Set` | 24 | `_CrabsRelease` | Release rollup |

### 12.2 Gating & Macro Protocol

* Every module wraps its code and test body in `#if _Seam >= _CrabsX` (compiled in at seam `X` and above).
* Only verbosity switches on equality: `#if _Seam == _CrabsX` includes `_Debug.h` (`_DROut`, `_DAssert` live); otherwise `_Release.h` (`_D*` compiled out while `_A*` always-on assertions stay active and arguments still evaluate once). `_Undef.h` clears macros between modules.
* **Pitfall:** Never gate test *assertions* on `#if _Seam == _CrabsX` if you expect them to compile into higher builds.

### 12.3 `TTestTree` vs. `Release(args)` Dispatch (Important Caveat)

`TestCase` has signature `const CHA* (*)(const CHA* args)`, returning `_NilP` on pass or an error string on failure. `TTestTree<Core, ..., Password>(args)` runs seams `1..23` in order, stopping on the first non-nil failure.

**Current Release-build nuance:** `_Seams/_Seams.cpp` sets `_SeamN = _CrabsRelease` (`24`) and branches:

```cpp
#if _Seam == _SeamN
  return SeamResult(Release(argss));
#else
  return SeamResult(TTestTree<Core, ..., Password>(argss));
#endif

```

Because `24.Release.hxx` currently runs a `TDoor`/`Slot` smoke test rather than invoking `TTestTree`, a default Release build verifies full-tree *compilation* of seams `1..23` plus execution of `Release(args)`, but does **not** execute seams `1..23` at runtime unless built with `-D_Seam=<n>` or a dedicated probe. Closing this gap so Release executes the full `TTestTree` is a top-priority item in §15.

---

## 13. Naming and Code Style (Chimera+)

Authoritative rules live in `__ChimeraPlus.md` and `AGENTS.md`:

* **Types & immutable members:** `UpperCamelCase`.
* **Mutable locals & struct members:** `lower_snake_case`; **private class members:** `lower_snake_case_` (trailing underscore).
* **Prefixes:** `T` marks **templates only** (`TArray`, `TBIn`, `TRoom`); plain structs/classes/enums carry no `T` prefix (`Op`, `Slot`, `PRNGState`).
* **Functions:** `CamelCase` (short accessors may be `snake_case`).
* **Macros:** `_UpperCamelCase` (`_NilP`, `_CrabsRelease`, `_CrabsExport`, `_DROut`). Never `UPPER_SNAKE` outside include guards (legacy `D_COUT` is retired—use `_DROut`).
* **Types:** ASCII width codes everywhere; `int`, `char`, and `bool` are banned outside `_ConfigHeader.h`.
* **Formatting:** `namespace _`, 2-space indent, K&R braces, 80-column wrap, Doxygen comments, constructors do no fallible work (use `Init()`).

---

## 14. Build, Verification & Pitfalls

Verified dev-box toolchain: `g++ 14.2.0`, `cmake 3.31.6`, Linux x86_64 (`clang++` is not installed locally). Do **not** invoke the generated root `Makefile`.

### 14.1 Canonical Single-TU Build

`_Seams/CMakeLists.txt` generates a one-line wrapper `.cpp` that includes `_Seams/_Seams.cpp` with `-std=gnu++23`:

```bash
cmake -S _Seams -B <build-dir> -DCMAKE_BUILD_TYPE=Release
cmake --build <build-dir> --clean-first -j8
<build-dir>/Crabs

```

Expected output: seam banner followed by `Unit tests completed successfully! (:-)+=<` and exit code `0`.

> **Stale-Header Pitfall:** CMake's generated single-TU wrapper does not reliably track transitive header edits across sibling repositories. Pass `--clean-first` (or remove the `.o`) after editing headers so you never test stale object code.

### 14.2 Deterministic FP & ASan Verification

* **Determinism builds (for downstream RL/physics consumers):** Compile with `-fno-fast-math -ffp-contract=off` so scalar and SIMD-vectorized paths cannot diverge from FMA contraction or reassociation.
* **ASan runtime sanity (catches stack recursion and OOBs missed by Release):**
```bash
g++ -std=gnu++23 -x c++ -g -fsanitize=address -fno-omit-frame-pointer \
  -fno-fast-math -ffp-contract=off \
  -I _Seams -I . -o /tmp/crabs-asan _Seams/_Seams.cpp
ASAN_OPTIONS=detect_leaks=0 /tmp/crabs-asan

```


* **YAML↔Header Parity Gate:** Verify `_Seams/_Seams.yaml` entry order matches `_Seams/_Seams.cpp` `#define` numbers (`AGREE: 24 seams`, exit `0`) before any downstream resync or release tag.

---

## 15. Status, Gaps & Open Questions

### Settled Decisions

* Errors are low pointer values (`IsError()`); no exceptions in the core.
* One contiguous memory model (`Autoject` + `RAMFactory` + size headers + delete tombstoning).
* Single-TU builds with topological seam gating and YAML↔header parity.
* Runtime 16-bit type words (`DTB`) and deterministic `PRNGState` (`sizeof == sizeof(ISX)`).
* `_CrabsExport` as the cross-platform shared-library visibility macro.

### Open Items (Tracked Honestly)

1. **Release vs. `TTestTree` execution gap (§12.3):** Decide whether `Release(args)` in `24.Release.hxx` should invoke `TTestTree<Core, ..., Password>(args)` before its smoke test so the default Release binary executes all 24 seams at runtime, and change seam-19 PRNG checks from `#if _Seam == _CrabsRandom` to `#if _Seam >= _CrabsRandom`.
2. **Isolate `PRNGState` from `<random>`:** Split the zero-stdlib `PRNGState` / SplitMix64 implementation out of `Random.h` into a pure header (e.g., `Prng.h`, included by `Random.h`) so downstream zero-stdlib cores (`iGeek/GymBatch.h`) do not transitively pull `<random>`, `<cstdlib>`, and `<cmath>`.
3. **`Math.hxx` `Log_e` precision (§10.6):** Replacing the `[1, 2)` alternating series with `[1/sqrt(2), sqrt(2))` + `atanh` removes the ~`8e-4` error near `m = 2`, but touches `Pow` and `BigInt` numerics—requires explicit sign-off and regression tests.
4. **12-bit inline vs. 13-bit void encoding & `EB`/`MT` bit-12 overlap:** Reconcile `ASCIIListChineseRoom.md` (12-bit inline) against `Numbers.md` (13-bit void) and `ATypeEBBit0 = 12` vs. `ATypeMTBit0 = 9` before hardening new type encodings.
5. **`CrabsReset` & Room/List unification:** Implement `CrabsReset()` (group inverse), wire `TDoor`/`TWall`/`TRoom` constructors over live rings, and complete the `CrabsList` / Door-as-List-item migration.
6. **Spec-only subsystems:** Global arbitrary-width PODs (`GWA`–`GWL`), `TATypeMaps` beyond `MAC`/`MAD`, extended block serialization, Universal Addressing (`UIP` / polar routing), `LDNSA` DNS, and encryption envelopes remain RFC-level.
7. **Wide console output & Fil-C bounds:** `ROut` drops high bytes on `CHB`/`CHC`; full Fil-C `{ptr, lower}` bounds checking (`__RefactorPlan.md`) is unexecuted beyond delete tombstoning.
8. **Minor code/doc hygiene:**
* `_Release.h:114` redefines `_RReturn` over line `112` (recurring compiler warning across downstream builds).
* `_ConfigHeader.h` POD enum comment for `_FPD` says `15` (position is `12`); `AErrorParamErrorenous` (`34`) and `AErrorParamInvalid` (`35`) have swapped comment numbers.
* `TATypePODs` labels slots `15`/`19` as `TMD`/`TME` while `Types.md` names them `SSD`/`SSE`.
* Confirm upstream Apache-2.0 / Boost-1.0 attribution for the in-tree `Ryu` port prior to external release.



---

## 16. File Map

| Subsystem | Files |
| --- | --- |
| Config & ABI | `_Config.h`, `_ConfigHeader.h`, `_ConfigDefault.h`, `_ConfigFooter.h`, `_Debug.h`, `_Release.h`, `_Undef.h`, `_Package.hxx` |
| Type System | `AType.h`, `AType.hpp`, `AType.hxx`, `Homotuples.h`, `Homotuples.hpp`, `Binary.hpp` |
| Memory | `Autoject.h`, `Autoject.hpp`, `Autoject.hxx`, `Address.h`, `Address.hpp` |
| Containers | `Array.*`, `Stack.hpp`, `Matrix.hpp`, `List.hpp`, `Loom.hpp`, `Map.hpp`, `Book.hpp`, `Table.hpp`, `Dic.hpp`, `Set.hpp`, `String.hpp` |
| Uniprinter | `Uniprinter.hpp`, `Puff.*`, `Ryu.*`, `Stringf.*`, `ROut.*`, `RIn.*` |
| Serialization | `BSeq.*`, `BIn.*`, `BOut.*`, `Varint.hpp`, `Hash.hpp` |
| Crabs Machine | `Op.*`, `Operand.*`, `Slot.*`, `Door.hpp`, `Wall.hpp`, `Room.hpp`, `Crabs.*`, `CrabsList.*`, `Promise.*`, `Library.hpp`, `Mirror.h`, `Args.h` |
| Utilities | `Clock.*`, `Math.*`, `Random.*`, `Regex.hpp`, `File.*`, `BigInt.*`, `Password.*`, `Occlusion.h`, `Interrupts.*`, `Language.h`, `MorseCode.hxx`, `Event.h`, `Iterator.h`, `Error.*`, `Test.*` |
| Seams | `_Seams/_Seams.cpp`, `_Seams/_Seams.yaml`, `_Seams/_Config.h`, `_Seams/01.Core.hxx`..`24.Release.hxx`, `_Seams/CMakeLists.txt`, `_Seams/TestWords.h` |
| RFC Specs | `_Spec/Overview`, `_Spec/Data` (+ `MapTypes`), `_Spec/Protocol`, `_Spec/Crabs`, `_Spec/Addressing`, `_Spec/DNS` |

---

## 17. Further Reading

* `_Spec/Data/Types.md` — canonical POD table, bit patterns, and `GWA`–`GWL` proposal.
* `_Spec/Data/BSequences.md` — BSQ parameter headers and wire rules.
* `_Spec/Crabs/ASCIIListChineseRoom.md` — Room/List unification and encoding reconciliation notes.
* `_Spec/Protocol/RPCProtocol.md` — 16-byte frame format, QoS, and 3-byte map decomposition.
* `_Spec/Protocol/GroupAutomata.md` — algebraic `A = A * B` machine foundations.
* `AGENTS.md` and `__ChimeraPlus.md` — build commands, pitfalls, and full naming grammar.

# ASCIICrabs Design

Version: .02 — Proposed improvements
Date: 2026-12-13  
Repository: https://github.com/AStarStarship/ASCIICrabs  
Status: design reference, not a normative specification. Where this document disagrees with the code or the `_Spec/` RFCs, the code and RFCs govern.

---

## 1. What Crabs Is

ASCIICrabs is the dependency-free base of the AStarship native software stack. It delivers three subsystems and one verification discipline:

1. **The ASCII Data Type system** — a 16-bit runtime type word and a family of contiguous-memory data structures (`TArray`, `TStack`, `TList`, `TMap`, `TTable`, `TDic`, `TBook`, `TLoom`, `TMatrix`) that replace the C++ Standard Library containers.
2. **The Crabs machine** — the Chinese Room Abstract Stack (CRABS) interpreter, a single-threaded, data-driven abstract stack machine that executes SCRIPT expressions over ASCII Data Types.
3. **The Uniprinter** — a template printer/scanner layer featuring the Puff integer-to-string algorithm and an in-tree Ryu floating-point formatter.
4. **Seam testing** — every subsystem is gated behind a numbered seam and verified in topological order. A build at seam `N` compiles seams `1..N` and enforces strict upward-only dependencies.

Positioning in the stack:

```
  iGeek            contiguous data-driven RL gym, simulations, apps
    ^
  CrabsTK          concrete Chinese Room toolkit: web, Exo vector graphics,
    ^              plots, data records, IPC, identity, devices
  ASCIICrabs       ASCII Data Types, Crabs machine, Uniprinter, PRNG, seams
    ^              (this repository: no OS runtime, no hardware, no third-party deps)
  C++23 compiler
```

The machine takes John Searle's Chinese Room thought experiment literally as a software architecture: **Walls** supply contiguous memory blocks, **Doors** expose operations and communication channels, **Slots** carry ring-buffered messages, and an agent inside executes **Operations** (`Star`). The initial fixed Wall is the **Floor**. There is no separate simulator or global runtime object—the Room *is* the state.

The wire and machine protocol is **SCRIPT** (*Serial Chinese Room, Interprocess, and Telemetry*), specified across `_Spec/` (Data, Addressing, DNS, Crabs, and RPC Protocol). This document explains how the C++ implementation is structured, what is verified today, and which contracts downstream repos can rely on.

---

## 2. Design Axioms

These constraints shaped the codebase. Resolve ambiguous design decisions in favor of the axioms.

* **A1. Dependency-free.** Only C++23 and in-house AStarship code may be linked. No package managers, no vendored dependencies, no network access required to build. C/C++ standard headers are restricted to narrow leaf boundaries: `<cstdint>`-style fixed widths in `_ConfigHeader.h`, `<cstdio>` (`fputc`) in `ROut`, `<random>`/`<cstdlib>`/`<cmath>` above `namespace _` in `Random.h` (tracked for isolation), libm wrappers in `Math`, and OS file shims (`fopen`/`dirent`) in `File.h`. Ryu is an in-tree port of Ulf Adams' algorithm mapped onto ASCII Data Types.
* **A2. One memory model.** Every dynamically sized object is one contiguous, word-aligned block with a size header at offset `0` and payload immediately after. No side tables, no pointer graphs, no hidden background allocator.
* **A3. Types are runtime data.** A 16-bit ASCII type word travels alongside values on the wire (`BSeq`), in heterogeneous containers (`TList`, `TDic`), and inside `ATypeValue`. Type metadata is not erased at compile time.
* **A4. Errors are values, not control flow.** Exceptions are banned in core code (the opt-in `RoomCrashException` in `Interrupts.h` is compiled out unless `_CrabsUsingInterrupts` is defined). Errors are encoded as low pointer-sized integers tested via `IsError()`.
* **A5. One translation unit per executable.** Each executable compiles a single `.cpp` that includes the active library slice. Unity compilation is the default architecture, keeping macro state, seam visibility, and `namespace _` uniform.
* **A6. Seams, not stubs.** Every subsystem owns a numbered seam in `_Seams/_Seams.yaml` and a corresponding test unit. Lower seams cannot see higher symbols.
* **A7. Measure the machine.** Hot structures carry `alignas(ACPUCacheLineSize)`, integer formatting avoids division loops via LUTs and shift thresholds, and inter-room transport uses lock-free SPSC rings. Performance claims are tied to concrete algorithms and measured binaries.
* **A8. ASCII naming discipline (Chimera+).** Three-letter uppercase width codes (`IUA`, `ISC`, `FPC`, `DTB`), `T` prefix strictly for templates, immutable members `UpperCamelCase`, mutable members `lower_snake_case`, macros `_UpperCamelCase`.

---

## 3. Architecture at a Glance

```
            +----------------------------------------------------+
            |  _Spec/  RFC: Types, Addressing, Protocol, Crabs   |
            +----------------------------------------------------+
                              ^ implements
  +---------------------------+------------------------------------+
  |  Crabs machine    Crabs, Operand/Op, BIn/BOut, Room/Door/Slot  |
  +----------------------------------------------------------------+
  |  Serialization    B-Seq (BSQ), BOutWrite, BInRead, Varint      |
  +----------------------------------------------------------------+
  |  Uniprinter       TPrint, Puff, Ryu, Stringf, ROut/RIn         |
  +----------------------------------------------------------------+
  |  Containers       Array, Stack, Matrix, Loom, List, Map,       |
  |                   Book, Table, Dic, Set, Homotuples, String    |
  +----------------------------------------------------------------+
  |  Utilities        Clock, Math, Random/PRNG, Regex, File,       |
  |                   BigInt, Password, Hash, Occlusion, Promise   |
  +----------------------------------------------------------------+
  |  Type metadata    AType.h / AType.hpp / AType.hxx              |
  +----------------------------------------------------------------+
  |  Config & ABI     _ConfigHeader -> _ConfigDefault -> Footer    |
  +----------------------------------------------------------------+
                              ^
  +---------------------------+------------------------------------+
  |  Seams            01.Core ... 24.Release (TTestTree / Release) |
  +----------------------------------------------------------------+
```

### 3.1 Module File Format

Each module splits cleanly across up to three files:

| Extension | Role |
|-----------|------|
| `.h` | Declarations: structs, enums, prototypes, inline leaf helpers. |
| `.hpp` | Template definitions and header-visible generic implementations. |
| `.hxx` | Implementation included once by the single translation unit (`_Package.hxx`). |

Every source file opens with `// Copyright AStarship <https://astarship.net>.` and one blank line, uses its own include guard (`_Crabs<Name><Ext>`—a `.hpp` never reuses its sibling `.hxx` guard), and opens `namespace _`. Any `namespace _` opened inside a `#if _Seam >= ...` block must close inside the same block.

---

## 4. Configuration, Platform & ABI Layer

`<_Config.h>` is the single platform seam, composed in three ordered stages:

1. **`_ConfigHeader.h`** — platform/CPU detection, fixed-width primitive typedefs, ASCII POD type enum, `ASCIIError` enum, `_NilP`, and portability macros (`_CrabsExport`).
2. **`_ConfigDefault.h`** — overridable build defaults (room size, string encoding, native float, boolean width). Seam configurations (`_Seams/_Config.h`) inject `#define _Seam ...` **between** `_ConfigHeader.h` and `_ConfigDefault.h` so the active seam is known before derived types expand.
3. **`_ConfigFooter.h`** — derived aliases (`CHR`/`CHD`, word-sized integers, `ACRBytes`, `AFloorSize`), 128-bit integer definitions, and hash prime seeds (`_PrimeLargestIUB`/`IUC`/`IUD`).

### 4.1 Platform Detection

| Macro | Meaning |
|-------|---------|
| `_Platform` | `_PLATFORM_NONE` (bare metal) through Linux, Windows, macOS, Android, Emscripten, WASM, FreeRTOS. |
| `_CPU` | `_CPU_X86` through `_CPU_ARM64` (32/64-bit variants). |
| `_CPUSize` | 16/32/64-bit word width derived from `__SIZEOF_POINTER__`. |
| `_CPUBytesLog2` | `log2` of pointer byte width, used for word-alignment shifts. |
| `_CPUEndian` | Little/big endianness; wire encoders emit bytes explicitly so host endianness does not leak onto the wire. |
| `_CPUCacheLineSize` | Defaults to `64` (`ACPUCacheLineSize`); used for `alignas()` on hot structs and minimum socket sizing. |

### 4.2 Key Defaults

| Constant | Default | Meaning |
|----------|---------|---------|
| `_CrabsRoomBytes` (`ACRBytes`) | `1 << 20` (1 MiB) | Static room allocated by `StdCrabs()`. |
| `_CrabsFloorSize` (`AFloorSize`) | `1024` (`TRoom::FloorSize = 2048`) | Default floor block size in bytes. |
| `_CrabsStackCountMaxDefault` | `32` / `16` (width-dependent) | Default operand stack depth. |
| `SlotBytesMin` | `32` (`_CrabsSlotSizeMin` = 1 cache line) | Minimum ring socket size. |
| `_CrabsBufferSizeRX/TX` | `32767` | `BIn`/`BOut` ring buffer ceilings. |
| `CrabsParamsMax` / `BSQMax` | `420` (macro `_CrabsParamsMax = 32767`) | Maximum BSQ parameter count tested by the scanner. |
| `_LargestSTR` | `_StringTypeA` (UTF-8) | Native string encoding. |
| `_FPNative` | `FPD` (`double`) | Native floating-point type. |
| `_BOLSize` | `4` | Storage width of `BOL` in bytes. |

### 4.3 Primitive Aliases & Width Contracts

| Code | Underlying Type | Width / Notes |
|------|-----------------|---------------|
| `CHA` / `CHB` / `CHC` | `char8` / `char16` / `char32` | 1 / 2 / 4-byte Unicode code units. |
| `CHR` / `CHD` | `CHA` / `CHC` | Regular / double char selected by `_LargestSTR`. |
| `CHL` / `CHN` | `CHA`/`CHC` / `wchar_t` | Largest char / native wide char. |
| `ISA`..`IUD` | `int8`..`uint64` | Signed (`IS*`) and unsigned (`IU*`) widths A=1, B=2, C=4, D=8 bytes. |
| `ISE` / `IUE` | `__int128` or struct fallback | 16-byte signed/unsigned integers. |
| `ISN` / `IUN` | `int` / `unsigned int` | Native integer. |
| `ISW` / `IUW` / `ISX` | `intptr_t` / `uintptr_t` | CPU-word integers; container size headers and PRNG slots align to word width. |
| `FPC` / `FPD` / `FPE` | `float` / `double` / `long double` | 4 / 8 / 16-byte IEEE-754 floats (software struct fallback if no FPU). |
| `BOL` | `int` | **4 bytes** (`_BOLSize = 4`). Deliberately wider than `bool`. |
| `ERC` | `ISW` | Error code width. |
| `DTW` / `DTB` / `DTC` / `DTD` | `IUW` / `IUB` / `IUC` / `IUD` | ASCII Data Type words of word / 2 / 4 / 8-byte width. |
| `TMC` / `TMD` / `TMS` / `TME` | `IUC` / `ISD` / `IUD` | 32-bit and 64-bit timestamps. |

> **ABI Warning (`BOL` vs. `IUA`):** Because `BOL` is 4 bytes, downstream dense Structure-of-Arrays (SoA) buffers or zero-copy FFI/DLPack tensors that expect 1-byte boolean flags **must use `IUA` (`0` or `1`)**, reserving `BOL` for C++ predicate returns outside packed byte buffers.

### 4.4 Shared-Library Export Macro (`_CrabsExport`)

`_ConfigHeader.h` defines `_CrabsExport` (guarded by `#ifndef _CrabsExport`) so downstream C ABIs (`iGeek`, `CrabsTK`) can compile shared objects under `-fvisibility=hidden` without inventing per-repo visibility boilerplate:

* **Windows (`_WIN32`):** Expands to `__declspec(dllexport)` when `_CrabsBuildShared` is defined, otherwise `__declspec(dllimport)`.
* **POSIX (GCC/Clang):** Expands to `__attribute__((visibility("default")))`.

Verified via a shared-object stub compiled with `-shared -fPIC -fvisibility=hidden`: symbols annotated with `_CrabsExport` export in `nm -D --defined-only`, while unannotated internal symbols stay hidden.

---

## 5. The ASCII Data Type System

### 5.1 The 16-Bit Type Word

Every runtime type descriptor packs into a 16-bit word (`DTB`, documented in `TPrintAType` and `_ConfigHeader.h`):

```
 b15   b14:b13   b12:b9   b8:b7   b6:b5   b4:b0
+-----+---------+--------+-------+-------+-------+
| CNS |   MD    |   MT   |  SW   |  VT   |  POD  |
+-----+---------+--------+-------+-------+-------+
  ^       ^        ^        ^       ^       ^
  |       |        |        |       |       +-- POD 0..31: primitive/logical type
  |       |        |        |       +---------- VT: vector kind (VHT/ARY/SCK/MTX)
  |       |        |        +------------------ SW: size width of the element/header
  |       |        +--------------------------- MT: map/container class
  |       +------------------------------------ MD: modifier (plain/pointer/index/user)
  +-------------------------------------------- CNS: const flag
```

| Field | Bits | Enum | Meaning |
|-------|------|------|---------|
| `POD` | `b4:b0` | `ATypePODBits = 5` | 32 POD types (`0..31`). |
| `VT` | `b6:b5` | `ATypeVTBit0 = 5` | `_VHT` homotuple, `_ARY` array, `_SCK` socket, `_MTX` matrix. |
| `SW` | `b8:b7` | `ATypeSWBit0 = 7` | Size-width code `_1Byte`..`_4Byte` (`A`–`D`). |
| `MT` | `b12:b9` | `ATypeMTBit0 = 9` | Map/container type (`MAC`/`MAD` implemented; extended classes in RFC). |
| `MD` | `b14:b13` | `ATypeMDBit0 = 13` | `_Unmodified`, `_Pointer`, `_CrabsIndex`, `_UserDefined`. |
| `CNS` | `b15` | `ATypeCNSBit = 15` | Constant qualifier. |

`ATypeEBBit0 = 12` marks the extended-block bit, overlapping the high bit of `MT`. This overlap is tracked for formal reconciliation.

### 5.2 POD Types 0–31

The 32 POD codes mirror the 32 ASCII C0 control codes and follow a regular bit rule for types `1..19`: `POD = (size_code << 2) | kind`, where `kind` is `00` (float), `01` (unsigned int), `10` (signed int), `11` (character / subsecond ID), and `size_code` is `0..4` (1, 2, 4, 8, 16 bytes):

| # | Code | Meaning | # | Code | Meaning |
|---|------|---------|---|------|---------|
| 0 | `NIL` | Nil / unfilled sentinel | 16 | `FPE` | 128-bit float |
| 1 | `IUA` | 8-bit unsigned | 17 | `IUE` | 128-bit unsigned |
| 2 | `ISA` | 8-bit signed | 18 | `ISE` | 128-bit signed |
| 3 | `CHA` | 8-bit UTF-8 char | 19 | `SSE` | 128-bit Subsecond ID |
| 4 | `FPB` | 16-bit float | 20 | `PCa` | Plain Context `a` |
| 5 | `IUB` | 16-bit unsigned | 21 | `PCb` | Plain Context `b` |
| 6 | `ISB` | 16-bit signed | … | … | … |
| 7 | `CHB` | 16-bit UTF-16 char | 31 | `PCl` | Plain Context `l` |
| 8 | `FPC` | 32-bit float | | | |
| 9 | `IUC` | 32-bit unsigned | | | |
| 10 | `ISC` | 32-bit signed | | | |
| 11 | `CHC` | 32-bit UTF-32 char | | | |
| 12 | `FPD` | 64-bit float | | | |
| 13 | `IUD` | 64-bit unsigned | | | |
| 14 | `ISD` | 64-bit signed | | | |
| 15 | `SSD` | 64-bit Subsecond ID | | | |

`NIL` (`0`) serves as both the empty type and the wire completion sentinel: in RPC lists, zeroed type slots mean "in flight", while non-nil types signal transfer complete. Note: `TATypePODs` prints slots `15`/`19` as `TMD`/`TME` even though `_Spec/Data/Types.md` names them `SSD`/`SSE` and `_ConfigHeader.h` aliases `_TMD = _ISD` (`14`).

### 5.3 Vector Types & Homotuples

| `VT` | Code | Meaning |
|------|------|---------|
| `0b00` | `VHT` | Vector of homotuples (1–4 contiguous elements of one POD; arity encoded in `SW`). |
| `0b01` | `ARY` | Contiguous array (`TArray`). |
| `0b10` | `SCK` | Ring-buffer socket (`Slot`). |
| `0b11` | `MTX` | Multi-dimensional matrix (`TMatrix`). |

`Homotuples.h` declares 57 fixed POD vector types (19 PODs × arities 2, 3, 4: `ISC2`, `FPC2`, `FPC4`, `IUC4`, …) plus `THomoT<T, N>`. Illegal size combinations (such as a 1-byte array of 2-byte elements) are repurposed as homotuple encodings.

### 5.4 Map Types

The 4-bit `MT` field names the container class for mapped words. The RFC (`_Spec/Data/MapTypes/README.md`) enumerates Object, Array, Stack, Matrix, B-Sequence, B-Stream, List, Loom, Book, Dictionary, and Map classes. The current `TATypeMaps` table in `AType.hpp` names only two (`MAC` = 0, `MAD` = 1) and marks the rest reserved or invalid. When a composite type crosses the RPC wire it is decomposed into the 3-byte 22-bit form `[MapKind:2][KeyType:5][ValueType:5][SizeType:5][DataType:5]` (big-endian).

### 5.5 Modifiers and Const

| `MD` | Meaning |
|------|---------|
| 0 `_Unmodified` | Value stored in place. |
| 1 `_Pointer` | Value is a pointer to the datum. |
| 2 `_CrabsIndex` | Value is an offset into the Crabs stack/List. |
| 3 `_UserDefined` | Implementation-defined. |

`CNS` is the const flag.

### 5.6 Plain Context Types

Types 20–31 (`PCa`…`PCl`) are the Plain Context Types. Each POD type may be remapped to a different POD type 1–19 with a 5-bit remap code stored in a 64-bit context word (`ATypeRemapEP`). The remap word is the `ctxt` field of the Crabs machine.

The `_Spec/Data/Types.md` RFC goes further and repurposes types 20–31 as Global Arbitrary-Width POD Types (`GWA`…`GWL`). The implementation currently supports the Plain Context remap form.

### 5.7 Extended Types

Above the 32 POD types, the RFC defines Extended Mappable (EM, 0–511) and Extended Standard (ES, 512–8191) sets. The scanner and `BOutWrite` currently handle the POD, string, and array families directly; extended block types are reserved.

### 5.8 Type Helpers

`AType.h`, `AType.hpp`, and `AType.hxx` provide the constexpr toolkit: `CATypePOD<T>()`, `ATypePack`, `ATypeIsPOD`, `ATypeSizeOfPOD`, `ATypeAlignMask`, `ATypeValue`, and the string tables used by the Uniprinter.

---

## 6. Memory Model

Every dynamically sized object is a contiguous, word-aligned block with a size header at offset 0. `Autoject` holds `{IUW* origin, RAMFactory ram}`. `RAMFactory` is a function pointer that allocates, grows, or deletes. `TBUF` provides a stack buffer with size header; `Autobuffer` spills to the heap when the stack buffer is insufficient. `Delete()` tombstones the size header to zero before freeing. `ArrayCopy`, `ArrayFill`, `ArrayShiftUp`, and `ArrayShiftDown` replace `memcpy`/`memmove`/`memset`. Errors are low pointer values tested with `IsError()`. `_NilP` is `nullptr`.

---

## 7. Serialization — B-Sequences

A B-Sequence (BSQ) describes a byte-stream layout using ASCII Data Types. The header is `{num_params, p_1..p_n}` — an array of 8-bit type codes (`DTB`). `TTSQ<...>()` is a constexpr variadic template that emits a single ROM copy. `BOutWrite` writes type-tagged values into a `TBOut` ring, computes a rolling hash, and uses little-endian byte order. `BInRead` scans word-aligned data and verifies the hash. `TBIn`/`TBOut` are ring-buffer sockets with volatile head counters (SPSC lock-free). `BInAttach` links a producer and consumer over a shared ring. A frame is complete when all its BSQ types are non-nil.

---

## 8. The Crabs Machine

The Crabs struct is cache-line aligned and holds the operand stack, BIn/BOut state, hash, context word, and result. An `Operand` implements `virtual const Op* Star(CHC index, Crabs* crabs)`. An `Op` carries `name`, `in`, `out`, `description`, `pop`, `close`, `default_op`, and `evaluation`. `CrabsScanBIn` is the FSM that dispatches ops. Expressions are sequences of stack operations that end when the operand stack is empty.

Two Rooms connected by opposing SPSC rings implement round-robin RPC with no threads or locks. The seam-17 test demonstrates this with wraparound.

Promises are Slots carrying a state word (pending/fulfilled/rejected) and ride the ordinary scan/dispatch path.

**Machine status (honest):**  
`CrabsInit`, `CrabsScanBIn`, Push/Pop, BIn/BOut rings, two-room RPC, and promise state helpers are real. `CrabsReset()` returns nil. `TDoor`/`TWall`/`TRoom` constructors do not yet wrap real rings. List/Room unification is a direction, not a finished migration.

---

## 9. The Uniprinter

A printer is any type that implements `operator<<`. `TSPrinter` writes into a bounded string. `ROut` writes to stdout; its `Print(CHA)` leaf calls `fputc` and must not route back through `operator<<` (mutual recursion causes stack overflow under ASan).

The Puff algorithm removes most division from integer-to-decimal conversion via two-digit and four-digit LUTs, shift-threshold digit counting, and 8-digit chunking with intermediates widened to `IUC` to avoid partial-register stalls. Ryu (`TRyuF2S`/`TRyuD2S`) provides shortest-round-trip IEEE-754 conversion. `Stringf` formatters (`Hexf`, `Centerf`, `Headingf`, etc.) replace `printf`. Console output is exact for `CHA` and lossy for `CHB`/`CHC`.

---

## 10. Containers & Supporting Modules

`TArray`/`TStack`/`TMatrix` are length-prefixed homogeneous blocks. `TLoom` is a contiguous block plus a map of offsets. `TList` is a heterogeneous `(offset, type)` stack. `TMap` is sparse sorted. `TBook` is a List whose index 0 is a Loom of keys. `TTable` adds piles and a sorted-hash integrity check. `TDic` is a List plus a Table. `Set` and the 57 homotuples are POD. `String` is a bounded character stack.

`Random.h` provides a deterministic SplitMix64 `PRNGState` (`sizeof == sizeof(ISX)`) with `PRNGSeed(s, base, env) = base ^ (env * 0x9E3779B97F4A7C15ULL)`. The `env == 0` identity invariant is required for batch-invariance. Legacy `<random>` wrappers stay above `namespace _` and are banned in deterministic stepping. `Math` provides libm-style kernels; `Log_e` currently has ~`8e-4` error near `m = 2`. `Clock`, `BigInt` (base `10^9`), `Password` (SHA-256), `Regex` (bounded AST), `File` (OS shim), `Occlusion` (headless DDA), and optional `Interrupts` complete the leaf utilities.

---

## 11. Downstream Consumer Contract

**Safe to build on today:** fixed-width aliases, 16-bit `DTB` words, `Autoject`/`RAMFactory`, contiguous containers, `TSPrinter`/`Puff`/`Ryu`, `BIn`/`BOut`/`BInAttach`, `PRNGState`/`PRNGSeed`/`PRNGNext`, `_CrabsExport`, and the 24-seam base offset.

**Quarantined (do not depend on yet):** `TRoom` inheritance and `TDoor`/`TWall`/`TRoom` constructors, `CrabsReset()`, unreconciled 12-bit/13-bit encodings, `GWA`–`GWL`, `TATypeMaps` beyond `MAC`/`MAD`, `<random>` Mersenne Twister in deterministic loops, `Interrupts.h`, and wide-char `ROut`.

---

## 12. Test Architecture: Seams

Seam numbers are topological. `_Seams/_Seams.yaml` and `_Seams/_Seams.cpp` are verified in lockstep (`AGREE: 24 seams`).

| # | Seam | Module | # | Seam | Module |
|---|------|--------|---|------|--------|
| 1 | `_CrabsCore` | Types, config, errors | 13 | `_CrabsMap` | `TMap` |
| 2 | `_CrabsIToS` | Puff integer→string | 14 | `_CrabsTable` | `TTable`, hashing |
| 3 | `_CrabsFToS` | Ryu / Grisu2 float→string | 15 | `_CrabsDictionary` | `TDic` |
| 4 | `_CrabsUniprinter` | Printer, formatters, BigInt | 16 | `_CrabsOp` | `Op`/`Operand`, `BIn`/`BOut` |
| 5 | `_CrabsClock` | Timestamps, calendar | 17 | `_CrabsRoom` | `Room`/`Door`, SPSC RPC |
| 6 | `_CrabsArray` | `TArray`, `ArrayCopy` | 18 | `_CrabsMathCore` | Math kernels |
| 7 | `_CrabsStack` | `TStack` | 19 | `_CrabsRandom` | `PRNGState` / Random |
| 8 | `_CrabsString` | `TString`, `SScan` | 20 | `_CrabsFile` | OS file shim |
| 9 | `_CrabsRegEx` | AST regex | 21 | `_CrabsPromise` | Promises |
| 10 | `_CrabsLoom` | `TLoom` | 22 | `_CrabsScript` | SCRIPT integration |
| 11 | `_CrabsList` | `TList`, `BSeq` | 23 | `_CrabsPassword` | SHA-256 password |
| 12 | `_CrabsBook` | `TBook`, `Set` | 24 | `_CrabsRelease` | Release rollup |

Every module wraps its body in `#if _Seam >= _CrabsX`. Only verbosity switches on equality. A default Release build currently executes `Release(args)` (a smoke test) rather than the full `TTestTree`. Closing this gap so Release runs the entire ladder is open.

---

## 13. Naming and Code Style (Chimera+)

- Types and immutable members: `UpperCamelCase`.
- Mutable locals and struct members: `lower_snake_case`; private class members: `lower_snake_case_`.
- `T` prefix marks templates only. Plain structs carry no prefix.
- Functions: `CamelCase`.
- Macros: `_UpperCamelCase`. Never `UPPER_SNAKE` outside include guards.
- ASCII width codes everywhere. `int`, `char`, and `bool` are banned outside the config layer.
- `namespace _`, 2-space indent, K&R braces, 80 columns, Doxygen comments.

---

## 14. Build, Verification & Pitfalls

Verified toolchain: `g++ 14.2.0`, `cmake 3.31.6`, Linux x86_64. Do not invoke the generated root `Makefile`.

```bash
cmake -S _Seams -B <build-dir> -DCMAKE_BUILD_TYPE=Release
cmake --build <build-dir> --clean-first -j8
<build-dir>/Crabs
```

Expected: seam banner followed by `Unit tests completed successfully! (:-)+=<`, exit 0.

Pass `--clean-first` after header edits to avoid testing stale single-TU objects. Determinism builds use `-fno-fast-math -ffp-contract=off`. ASan (`ASAN_OPTIONS=detect_leaks=0`) catches recursion and OOBs. Verify YAML↔header parity (`AGREE: 24 seams`) before any release tag.

---

## 15. Status, Gaps & Open Questions

**Settled:** Errors are low pointer values. One contiguous memory model. Single-TU builds with topological seam gating. Runtime 16-bit type words. Deterministic `PRNGState`. `_CrabsExport` as the shared-library visibility macro.

**Open:**

1. Release vs. `TTestTree` execution gap — decide whether `Release(args)` should invoke the full tree.
2. Isolate `PRNGState` from `<random>` into a pure header so downstream zero-stdlib cores do not transitively pull standard library headers.
3. `Math.hxx` `Log_e` precision (~`8e-4` error near `m = 2`).
4. 12-bit inline vs. 13-bit void encoding and `EB`/`MT` bit-12 overlap.
5. `CrabsReset` and Room/List unification.
6. Spec-only subsystems (`GWA`–`GWL`, extended maps, UIP, LDNSA, encryption envelopes).
7. Wide console output and full Fil-C bounds.
8. Minor comment and label drift (`_FPD` comment, `TATypePODs` `TMD`/`TME` vs. `SSD`/`SSE`, `_RReturn` redefinition warning, Ryu attribution confirmation).

---

## 16. File Map

| Subsystem | Files |
|-----------|-------|
| Config & ABI | `_Config.h`, `_ConfigHeader.h`, `_ConfigDefault.h`, `_ConfigFooter.h`, `_Debug.h`, `_Release.h`, `_Undef.h`, `_Package.hxx` |
| Type System | `AType.h`, `AType.hpp`, `AType.hxx`, `Homotuples.h`, `Homotuples.hpp`, `Binary.hpp` |
| Memory | `Autoject.h`, `Autoject.hpp`, `Autoject.hxx`, `Address.h`, `Address.hpp` |
| Containers | `Array.*`, `Stack.hpp`, `Matrix.hpp`, `List.hpp`, `Loom.hpp`, `Map.hpp`, `Book.hpp`, `Table.hpp`, `Dic.hpp`, `Set.hpp`, `String.hpp` |
| Uniprinter | `Uniprinter.hpp`, `Puff.*`, `Ryu.*`, `Stringf.*`, `ROut.*`, `RIn.*` |
| Serialization | `BSeq.*`, `BIn.*`, `BOut.*`, `Varint.hpp`, `Hash.hpp` |
| Crabs Machine | `Op.*`, `Operand.*`, `Slot.*`, `Door.hpp`, `Wall.hpp`, `Room.hpp`, `Crabs.*`, `CrabsList.*`, `Promise.*`, `Library.hpp`, `Mirror.h`, `Args.h` |
| Utilities | `Clock.*`, `Math.*`, `Random.*`, `Regex.hpp`, `File.*`, `BigInt.*`, `Password.*`, `Occlusion.h`, `Interrupts.*`, `Language.h`, `MorseCode.hxx`, `Event.h`, `Iterator.h`, `Error.*`, `Test.*` |
| Seams | `_Seams/_Seams.cpp`, `_Seams/_Seams.yaml`, `_Seams/_Config.h`, `_Seams/01.Core.hxx`..`24.Release.hxx`, `_Seams/CMakeLists.txt` |
| RFC Specs | `_Spec/Overview`, `_Spec/Data` (+ `MapTypes`), `_Spec/Protocol`, `_Spec/Crabs`, `_Spec/Addressing`, `_Spec/DNS` |

---

## 17. Further Reading

- `_Spec/Data/Types.md` — canonical POD table, bit patterns, and `GWA`–`GWL` proposal.
- `_Spec/Data/BSequences.md` — BSQ parameter headers and wire rules.
- `_Spec/Crabs/ASCIIListChineseRoom.md` — Room/List unification and encoding reconciliation notes.
- `_Spec/Protocol/RPCProtocol.md` — 16-byte frame format, QoS, and 3-byte map decomposition.
- `_Spec/Protocol/GroupAutomata.md` — algebraic `A = A * B` machine foundations.
- `AGENTS.md` and `__ChimeraPlus.md` — build commands, pitfalls, and full naming grammar.