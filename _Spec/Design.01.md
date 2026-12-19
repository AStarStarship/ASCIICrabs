# ASCIICrabs Design

*Status: first draft. This is a design document, not a normative specification —
where it disagrees with code, the code and the RFC specifications win.*

## 1. What Crabs Is

ASCIICrabs is the dependency-free base of the AStarship native software stack.
It implements three things and one discipline:

1. **The ASCII Data Type system** — a 16-bit type word and a family of
   contiguous-memory data structures (`Array`, `Stack`, `List`, `Map`, `Table`,
   `Dic`, …) that together replace the C++ standard library containers.
2. **The Crabs machine** — the Chinese Room Abstract Stack (CRABS) interpreter,
   a single-threaded, data-driven abstract stack machine that runs SCRIPT
   expressions over ASCII Data Types.
3. **The Uniprinter** — a printer/scanner framework with the Puff integer
   printing algorithm and Ryu floating-point printing.
4. **Seam testing** — every feature is gated behind a numbered seam and has an
   in-order seam test. A build at seam N compiles seams 1..N and runs their
   tests in order.

Positioning in the stack:

```
  iGeek            applications, OS integration
    ^
  CrabsTK          concrete Chinese Room stack machine API, vector graphics,
    ^              sockets, threading, platform services
  ASCIICrabs       ASCII Data Types, Crabs machine, Uniprinter, seams
    ^              (this repository: no OS, no hardware, no third-party code)
  C++23 compiler
```

The machine is the office metaphor from John Searle's Chinese Room thought
experiment: *Walls* supply memory, *Doors* expose operations and communication,
*Slots* carry messages, and the man inside executes *Operations*. The initial
fixed Wall is the *Floor*. There is no separate floor module or machine-state
object — the room *is* the state.

The specification this implements is SCRIPT — **S**erial **C**hinese **R**oom,
**I**nterprocess, and **T**elemetry — consisting of the ASCII Data
Specification, the Universal Addressing Specification, the Crabs Specification,
and the RPC Protocol. The `_Spec/` tree is the RFC; this document explains how
the C++ implementation is organised and why it is shaped the way it is.

## 2. Design Axioms

These are the constraints that generated the code. When in doubt about a
design question, resolve it in favour of the axiom.

**A1. Dependency-free.** Only C++ (C++23) and ASCIICrabs/CrabsTK/iGeek code may
be linked. No package managers, no vendored libraries, no header-only
conveniences. The build must compile with no network. The standard library is
used only at leaf boundaries where the C++ runtime itself requires it:
`<cstdint>`-style fixed-width integers, `<cstdio>` for the `_ROut` console leaf,
`<random>/<cstdlib>/<cmath>` above `namespace _` in `Random.h`, and the C
system headers used by `File.h` for file I/O. Everything else — strings,
containers, sorting, formatting, memory — is in-house.

**A2. One memory model.** Every dynamically-sized object is a contiguous block
with a header at offset 0 and data after it. There is no second scheme, no
side tables, no arena plus heap split.

**A3. Types are data.** A 16-bit ASCII type word travels with values at
runtime. It is a first-class datum used by B-Sequences, `ATypeValue`, List
entries, and the scanner. Type information is not only a compile-time artefact.

**A4. Errors are values, not control flow.** No exceptions (the opt-in
`RoomCrashException` in `Interrupts.h` excepted, and it is compiled out unless
`_CrabsUsingInterrupts` is defined). Errors are encoded as small pointer-sized
values and tested with `IsError()`. The machine has a single error path:
disconnect, report, and let the caller decide.

**A5. One translation unit per executable.** The build compiles one `.cpp`
that `#include`s the entire library. A full-tree build is one compiler
invocation, which keeps macro/seam state consistent and makes unity builds the
default rather than an optimisation.

**A6. Seams, not stubs.** Every feature is gated on a numbered seam and tested
in order by `TTestTree`. A seam that cannot link or fails aborts the ladder
where the regression lives. New functionality is not "done" until it has a
seam.

**A7. Measure the machine.** Cache-line alignment on hot structures, LUT-driven
digit conversion with branchy digit-count detection, byte-at-a-time ring
buffers. Performance claims in this document are tied to an algorithm, not to
"it feels fast".

**A8. ASCII naming discipline (Chimera+).** Three-letter upper-case type codes
(`IUA`, `FPC`, `DTB`), `T` prefix only on templates, immutable members in
UpperCamelCase, mutable members in `lower_snake_case`, macros in
`_UpperCamelCase`. The naming grammar is part of the API.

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
  |  Type metadata    AType.h / AType.hpp / AType.hxx              |
  +----------------------------------------------------------------+
  |  Config           _ConfigHeader -> _ConfigDefault -> Footer    |
  +----------------------------------------------------------------+
                              ^
  +---------------------------+------------------------------------+
  |  Seams            01.Core ... 24.Release (TTestTree)           |
  +----------------------------------------------------------------+
```

Layering is enforced by the seam ladder (section 11), not by include
discipline alone. Each layer includes only lower layers, and the seam gate
(`#if _Seam >= _CrabsX`) makes a lower build physically unable to see a higher
type.

### 3.1 Module format

Each concept occupies up to three files with a fixed split:

| File | Contents |
|:-----|:---------|
| `.h`  | Declarations: structs, enums, function prototypes, inline leaf functions. |
| `.hpp`| Template definitions and code that must be visible to all translation units. |
| `.hxx`| Implementation, compiled once by the single translation unit. |

Every file starts with `// Copyright AStarship <https://astarship.net>.` and
one blank line, uses a guard named `_Crabs<Name><Ext>`, and opens
`namespace _`. A `.hpp` uses its own guard — never its sibling `.hxx` guard.
`_Seams/*/_Seams.cpp` files are generated and are not edited by hand.

## 4. Configuration and Platform Layer

`<_Config.h>` is the single platform seam. It includes, in order:

1. `_ConfigHeader.h` — platform and CPU detection, primitive type aliases,
   the ASCII POD type enum, error codes, `_NilP`, and compile-time constants.
2. `_ConfigDefault.h` — overridable defaults (room size, largest character
   type, native float, boolean width, string encoding).
3. `_ConfigFooter.h` — derived aliases (word-sized integers, `CHR`/`CHD`, the
   `ACRBytes`/`AFloorSize` constant set), 128-bit integer support, and the
   `_PrimeLargestIUB/IUC/IUD` hash seeds.

### 4.1 Detection

| Macro | Meaning |
|:------|:--------|
| `_Platform` | `_PLATFORM_NONE` (bare metal) … `_PLATFORM_OSX`; Linux, Windows, macOS, Android, Emscripten, WASM, FreeRTOS. |
| `_CPU` | `_CPU_X86` … `_CPU_ARM64`, plus aliases for 32/64-bit variants. |
| `_CPUSize` | 16/32/64-bit, derived from `__SIZEOF_POINTER__`. |
| `_CPUBytesLog2` | log2 of the pointer size, used for word alignment shifts. |
| `_CPUEndian` | Little/big; the serialization path writes bytes explicitly, so endianness does not leak into the wire format. |
| `_CPUCacheLineSize` | Defaults to 64; used by `alignas()` on hot structs and for slot minimum size. |

### 4.2 Key defaults

| Constant | Default | Meaning |
|:---------|:--------|:--------|
| `_CrabsRoomBytes` | `1 << 20` (1 MiB) | Static room used by `StdCrabs()`. |
| `_CrabsFloorSize` | 1024 | Initial fixed wall (floor) size in bytes. |
| `_CrabsStackCountMaxDefault` | 32 / 16 (size-dependent) | Operand stack depth. |
| `_CrabsSlotSizeMin` | one cache line | Minimum socket size. |
| `_CrabsBufferSizeRX/TX` | 32767 | BIn/BOut ring maximums. |
| `_CrabsParamsMax` | 32767 (macro), 420 (enum `CrabsParamsMax`) | Maximum BSQ parameters; 420 is what the scanner tests. |
| `_CrabsWallsMax` | 32767 | Wall count limit. |
| `_CrabsMaxErrors` | 32767 | Error count limit. |
| `_LargestSTR` | `_StringTypeA` (UTF-8) | Native string encoding. |
| `_FPNative` | `FPD` (double) | Native floating-point type. |
| `_BOLSize` | 4 | Boolean storage width. |

### 4.3 Primitive aliases

The three-letter codes are the vocabulary of the whole tree:

| Code | C type | Notes |
|:-----|:-------|:------|
| `CHA` / `CHB` / `CHC` | `char8` / `char16` / `char32` | UTF-8/16/32 code units. |
| `CHR` / `CHD` | `CHA` / `CHC` | "Regular" and "double" character, selected by `_LargestSTR`. |
| `CHL` / `CHN` | `CHA`/`CHC` / `wchar_t` | Largest char / native wide char. |
| `ISA`…`IUD` | `int8` … `uint64` | Fixed-width integers. |
| `ISE` / `IUE` | 128-bit | `__int128` where available, struct fallback otherwise. |
| `ISN` / `IUN` | `int` / `unsigned int` | Native int. |
| `ISW` / `IUW` | `intptr_t` / `uintptr_t` | CPU-word integers; container sizes use these. |
| `FPC` / `FPD` / `FPE` | `float` / `double` / `long double` | Floating point. |
| `BOL` | `int` (4 bytes) | Boolean; deliberately wider than `bool`. |
| `ERC` | `ISW` | Error code. |
| `DTW` / `DTB` / `DTC` / `DTD` | `IUW` / `IUB` / `IUC` / `IUD` | Type-word integer of word/byte/half/quad width. |
| `TMC` / `TMD` | `IUC` / `IUC` | 32-bit timestamps. |
| `TMS` / `TME` | `ISD` / `IUD` | 64-bit seconds timestamps. |

128-bit integers are provided by `__int128` on GCC/Clang and by a struct
fallback (`IUE`/`ISE` in `AType.h`) on compilers without it. `FPC`/`FPD`/`FPE`
likewise fall back to software structs on CPUs without an FPU.

## 5. The ASCII Data Type System

### 5.1 The type word

A type is a 16-bit word laid out as follows (see `TPrintAType` in
`Uniprinter.hpp` and the `AType*Bit0` enums in `_ConfigHeader.h`):

```
 b15   b14:b13   b12:b9   b8:b7   b6:b5   b4:b0
+-----+---------+--------+-------+-------+-------+
| CNS |   MD    |   MT   |  SW   |  VT   |  POD  |
+-----+---------+--------+-------+-------+-------+
  ^       ^        ^        ^       ^       ^
  |       |        |        |       |       +-- POD 0..31: primitive/logical type
  |       |        |        |       +---------- VT: vector kind (VHT/ARY/SCK/MTX)
  |       |        |        +------------------ SW: size width of the element type
  |       |        +--------------------------- MT: map/container type
  |       +------------------------------------ MD: modifier (plain/pointer/Crabs/user)
  +-------------------------------------------- CNS: const
```

| Field | Bits | Enum | Meaning |
|:------|:-----|:-----|:--------|
| POD | b4:b0 | `ATypePODBits = 5` | The 32 POD types (table below). |
| VT | b6:b5 | `ATypeVTBit0 = 5` | `_VHT` homogeneous tuple, `_ARY` array, `_SCK` socket, `_MTX` matrix. |
| SW | b8:b7 | `ATypeSWBit0 = 7` | Element size-width code `_1Byte`…`_4Byte` (A–D). |
| MT | b12:b9 | `ATypeMTBit0 = 9` | Map type (OBJ/ARR/…) or extended type block. |
| MD | b14:b13 | `ATypeMDBit0 = 13` | `_Unmodified`, `_Pointer`, `_CrabsIndex`, `_UserDefined`. |
| CNS | b15 | `ATypeCNSBit = 15` | Const flag. |

Note: `ATypeEBBit0 = 12` marks the extended-block bit, which overlaps the top
of MT by design — a mapped word with the EB bit set is an extended block
type. This overlap is documented in the enum but is an area where the code
and the RFC should be reconciled before it is hardened (section 14).

### 5.2 POD types 0–31

The 32 POD types mirror the 32 ASCII C0 control codes — the mnemonic anchor of
the whole naming system.

| # | Code | Meaning | # | Code | Meaning |
|:--|:-----|:--------|:--|:-----|:--------|
| 0 | `NIL` | Nil | 16 | `FPE` | 128-bit float |
| 1 | `IUA` | 8-bit unsigned | 17 | `IUE` | 128-bit unsigned |
| 2 | `ISA` | 8-bit signed | 18 | `ISE` | 128-bit signed |
| 3 | `CHA` | 8-bit char | 19 | `SSE` | 128-bit Subsecond Id |
| 4 | `FPB` | 16-bit float | 20 | `PCa` | Plain Context a |
| 5 | `IUB` | 16-bit unsigned | 21 | `PCb` | Plain Context b |
| 6 | `ISB` | 16-bit signed | … | … | … |
| 7 | `CHB` | 16-bit char | 31 | `PCl` | Plain Context l |
| 8 | `FPC` | 32-bit float | | | |
| 9 | `IUC` | 32-bit unsigned | | | |
| 10 | `ISC` | 32-bit signed | | | |
| 11 | `CHC` | 32-bit char | | | |
| 12 | `FPD` | 64-bit float | | | |
| 13 | `IUD` | 64-bit unsigned | | | |
| 14 | `ISD` | 64-bit signed | | | |
| 15 | `SSD` | 64-bit Subsecond Id | | | |

`NIL` is type 0 and also a legal value everywhere — it is the "not yet
filled" marker used by the RPC protocol to detect partially transmitted
frames (data types are 0 until filled; a non-nil type signals transfer
complete).

### 5.3 Vector types

The VT field turns any POD type into a container of that POD:

| VT | Code | Meaning |
|:---|:-----|:--------|
| 0b00 | `VHT` | Homogeneous tuple (1–4 elements of the same type). |
| 0b01 | `ARY` | Array. |
| 0b10 | `SCK` | Socket / ring buffer. |
| 0b11 | `MTX` | Matrix (multi-dimensional). |

The SW field (`_1Byte`–`_4Byte`) is the size code of the *element* type;
illegal combinations (for example a 1-byte array of 2-byte elements) are used
to encode homogeneous tuples, which is why `ATypeIsPOD`/`ATypeIsArray`-style
predicates exist rather than a single "is container" bit.

### 5.4 Map types

The 4-bit MT field names the container class for mapped words. The RFC
(`_Spec/Data/MapTypes/README.md`) enumerates the Object, Array, Stack, Matrix,
B-Sequence, B-Stream, List, Loom, Book, Dictionary, and Map classes; the
current `TATypeMaps` table in `AType.hpp` names only two (`MAC` = 0, `MAD` =
1) and marks the rest reserved or invalid, so mapped words beyond those are a
spec-level direction rather than a working encoding. When a composite type
crosses the RPC wire it is decomposed into the 3-byte 22-bit form
`[MapKind:2][KeyType:5][ValueType:5][SizeType:5][DataType:5]` (big-endian,
§5.2 of `RPCProtocol.md`), because one byte cannot carry both the container
class and its element types.

### 5.5 Modifiers and const

`MD` distinguishes four levels of indirection:

| MD | Meaning |
|:---|:--------|
| 0 `_Unmodified` | Value stored in place. |
| 1 `_Pointer` | Value is a pointer to the datum. |
| 2 `_CrabsIndex` | Value is an offset into the Crabs stack/List (used by List items and the scanner). |
| 3 `_UserDefined` | Implementation-defined. |

`CNS` is the const flag. Modifier-plus-const is how `const CHA*` and
`const Op*` are expressed in the type word — the C++ type system carries the
same information at compile time for the compiler, and the type word carries
it at run time for the scanner.

### 5.6 Plain Context Types

Types 20–31 (`PCa`…`PCl`) are the Plain Context Types. Each POD type may be
remapped to a different POD type 1–19 with a 5-bit remap code stored in a
64-bit context word: `_PCa` in b4:b0, `_PCb` in b9:b5, and so on
(`ATypeRemapEP` in `AType.h`). The remap word is the `ctxt` field of the Crabs
machine, which passes it to every expression call, so one binary can be
re-typed by changing configuration data instead of recompiling.

The `_Spec/Data/Types.md` RFC goes further and repurposes types 20–31 as
*Global Arbitrary-Width POD Types* (`GWA`…`GWL`) — user-defined widths up to
512 bits. The implementation currently supports the Plain Context remap form;
the global-arbitrary-width form is a spec-level direction (section 14).

### 5.7 Extended types

Above the 32 POD types, the RFC defines two extended sets:

* **EM (Extended Mappable)**, ids 0–511: `WLD`, `PTC`/`PTD` (pointers), `OBA`
  … `OBD` (objects with 1/2/4/8-byte size widths), `BSA`…`BSD` (B-Sequences),
  `TB0`–`TB3`, `BO0`–`BO8`, `DI0`–`DI5`, `LS0`–`LS2` (composite containers).
* **ES (Extended Standard)**, ids 512–8191: fixed-layout standard structures
  (`EB1K`, `EB2K`, …), with block types (`EB`) reserved for future use.

The implementation defines the EM range as enum values in `_ConfigHeader.h`
(`_EBCIX`, `_EBES`, `_EBI1K`, …) and the extended-type tables in `_Spec/Data/
ExtendedTypes.md`. The scanner and `BOutWrite` currently handle the POD, string,
and array families directly; extended block types are reserved.

### 5.8 Type helpers

`AType.h`, `AType.hpp`, and `AType.hxx` provide the constexpr toolkit used by
every other module:

* `CATypePOD<T>()`, `CATypeIS<T>()`, `CATypeIU<T>()`, `CATypeFP<T>()`,
  `CATypeVector<T, N>()`, `CATypeMap<T>()` — build type words from C++ types.
* `CASizeCode<T>()` / the size-width letters A–L — the SW field encoding.
* `ATypePack(...)` — assemble a type word from fields.
* `ATypeIsPOD`, `ATypeIsVarLength`, `ATypeIsCH`, `ATypeSizeOfPOD`,
  `ATypeAlignMask` — predicates and sizes.
* `ATypeTextFormat` / the `TATypePODs`, `TATypeVectors`, `TATypeMODs`,
  `TATypeMaps`, `TAErrors` string tables — type words to human-readable text.
* `ATypeValue` — a `(type, value, vmsb)` triple that can hold any ASCII value,
  including two-word values whose upper bits live in `vmsb_`.

A second, C++-side view of the same data exists as `ATypePtr`, `TType`, and
the `ATypeTextFormat` printers. The rule of thumb: the type word is the
authority on the wire and in memory; the C++ type is the authority inside a
function body.

### 5.9 Homotuples and strings

`Homotuples.h` pre-declares the 57 homogeneous tuples (19 POD types × 2-, 3-,
and 4-element vectors; `ISC2`, `FPC2`, `IUC4`, …) plus `THomoT<T, N>`.
`_Spec/Data/Strings.md` defines the two string shapes: `TString` (a Stack of
characters with total/count but no Unicode character count) and `TSRope`
(String Rope: a datum word for alignment, a Unicode character count, and the
String). The native encoding is UTF-8 (`_LargestSTR = _StringTypeA`); UTF-16
and UTF-32 are selectable at config time.

## 6. Memory Model

### 6.1 The RAMFactory

There is no global `operator new` contract and no allocator singleton. The
allocation primitive is a function pointer:

```cpp
typedef IUW* (*RAMFactory)(IUW* origin, ISW bytes);
```

The contract:

| Call | Meaning |
|:-----|:--------|
| `ram(_NilP, n)` | Allocate `n` bytes; nonzero `bytes` query returns the factory itself (so callers can discover the heap function). |
| `ram(origin, bytes)` | Resize an existing block. |
| `ram(origin, RAMFactoryDelete)` | Free the block. |

`RAMFactoryStack` and `RAMFactoryHeap` are the two provided implementations.
The function-pointer form means the allocator can be swapped per-object, and
seam injection can substitute a fixed buffer to make failures reproducible.

### 6.2 Autoject, TBUF, Autobuffer

An **Autoject** is the minimal owning handle:

```cpp
struct Autoject {
  IUW* origin;        //< First word of the object (the header).
  RAMFactory ram;     //< Allocate/resize/delete function.
};
```

`TBUF<Size>` is a word-aligned on-stack buffer whose first word stores the
buffer size, so a stack buffer is layout-compatible with a heap object.
`Autobuffer` is the small-object optimisation: if the requested size fits the
inline buffer it allocates there, otherwise it falls back to the heap — and
because the size word records which happened, deletion always goes through
the correct path. Containers built on this pattern can therefore work with
*zero dynamic memory* (the default for embedded and the Room), or with an
optional heap, without changing their API.

`TArrayFactory`/`TObjectFactory` expose `Stack` and `Heap` static methods;
`TArrayFactory::New/Resize/Delete` are the canonical container lifecycle.

### 6.3 Object header and alignment

Every object begins with its size in words (or bytes, depending on the
container), aligned so the payload begins on a CPU-word boundary. The header
makes the object self-describing for deletion, iteration, and corruption
checks. `ATypeAlignMask`/`TATypePtrUp`/`TATypePtrDown` round pointers to the
type's alignment; `alignas(ACPUCacheLineSize)` is applied to hot structures
(`Crabs`, `ACTXFrame`) so a scanning thread never straddles two cache lines
on the same access.

### 6.4 Contiguous container layouts

The canonical layouts (drawn in the header comments of `AType.hpp`):

```
Array   { total } [ element 0 ][ element 1 ]...
Stack   { total, count } [ ... ]
Matrix  { bytes, elems, dimensions } [ ... ]
List    { bytes, top } [ offset/type pairs ]...
Loom    { bytes, start } [ TMap of offsets ]
Map     { total, count } [ key/value ]...
Book    = List with a Loom at index 0
Table   = Map + hash map + piles
Dic     = List with a Table
```

The important consequences:

* A List's items are `(offset, type)` pairs; an item may be a POD, a nested
  map, or a reference to a slice of the same List. This is the heterogeneous
  stack the Crabs machine scans.
* `top` is the high-water offset, not a count; `count` is the number of items.
  Both are validated together (`TListIsValid`).
* A Book reserves index 0 for its key Loom, so key lookup never shifts the
  data section.
* A Table is a dense key-index hash map: a hashed key → 32-bit index → pile
  entries of `(hash, offset, count)`; `TableSizeMin = 64`.
* A Dic is a List plus a Table, giving O(1) key lookup in a heterogeneous
  container.

### 6.5 Deletion and tombstones

`TObjectFactory::Delete` first reads the size header, calls the factory's
delete, then writes `0` into the header word (a tombstone). Any later access
through a stale pointer sees a zero-length object rather than freed memory,
turning a use-after-free into a detectable no-op. The pattern is borrowed
from Fil-C-style memory-safety work (see `__RefactorPlan.md`); it is a
diagnostic aid, not a substitute for ownership discipline.

### 6.6 Errors as pointers

`IsError(pointer)` is `IUW(pointer) < AErrorTotal`. Valid pointers are
word-aligned and far above 42; error values are small integers cast to
pointers. This makes error propagation allocation-free and uniform across
return types (`const Op*`, `void*`, `Slot*`). `ASCIIError` enumerates the
codes 0–42 (`AErrorNil` through `AErrorImplementation`), and
`ASCIIErrorSTA()`/`TAErrors<>()` map a code to its text.

### 6.7 Ownership rules

* The object header is the authority on size; never free with a size that
  differs from the header.
* A container owns its storage through its factory; its elements are PODs or
  references, never owned pointers.
* Autojects may be copied as handles; the factory is the deleter.
* The Crabs machine never allocates: its room, stack, slots, and buffers are
  supplied by the caller (or by the static `StdCrabs()` room).

## 7. Serialization: B-Sequences

### 7.1 What a B-Sequence is

A **B-Sequence** (BSQ) is the type description of a byte stream — a
`printf`/`scanf` format string where the tokens are ASCII Data Type codes and
the description is itself an Array of bytes. Unlike a format string, a BSQ is
data: it can be built at run time, hashed, nested, and transmitted.

```
{n, p_1, ..., p_n}            // POD/object header
{n+1, STR, max_units, ...}    // string header
{n+1, ARx, cr_type, items}    // array header
   Foo <4, STR:32, ISA, ISB, ISC>:<NIL>   // example expression
```

The first byte is the parameter count. A BSQ with fewer observed parameters
than declared leaves the rest `NIL`; a BSQ with more observed parameters than
declared is an error. That rule is what makes RPC frames self-checking.

In C++, BSQs are built with variadic templates:

```cpp
template<const DTB... N>
constexpr const DTB* TTSQ() {
  static constexpr DTB Values[] = { DTB(sizeof...(N)), N... };
  return Values;
}
```

so `TTSQ<_IUC, _CHC, STR_, 32>()` produces a compile-time-constant array with
a single ROM copy. `TBSeq<ISY, DT>` wraps a params pointer for printing;
`BSQMax = 420` bounds the parameter count (`CrabsParamsMax` in the scanner).

### 7.2 Writing: `BOutWrite`

`BOutWrite(bout, params, args, pc_ctx)` walks the BSQ and writes each value
into the ring buffer:

* Values are written byte-by-byte, low byte first, regardless of host
  endianness — the wire format is defined by the algorithm, not by the CPU.
* Every byte is folded into an 8-bit rolling hash (`HashIUB(byte, hash)`),
  seeded with `_PrimeLargestIUB`; the hash travels with the frame and is
  checked by the reader.
* Capacity is checked against the *free* space between the read head and the
  write head (`TSlotSpace(start, stop, bytes)`), not the distance to the ring
  end, because a full ring has `stop == end` but zero space.
* Any overflow or invalid type returns an Error Op via `BOutError` without
  having advanced the heads past the last valid byte.

### 7.3 Reading: `BInRead`

`BInRead(bin, params, args, pc_ctx)` is the scanner: a byte-at-a-time state
machine (section 8.3) that assembles values from the ring, verifies the hash
against the BSQ, and either produces the argument vector or an error Op. The
scanner is also what `CrabsScanBIn` calls to parse a whole expression.

### 7.4 Varints and strings

`Varint.hpp` implements MSb (most-significant-bit) continuation encoding:
each byte contributes 7 value bits and a continuation bit, so small integers
cost one byte and 64-bit integers cost ten. Varints are used for lengths and
for the RPC payload length. Strings are nil-terminated character sequences;
`TString`/`TSRope` add total/count (and, for TSRope, a Unicode character
count), and `SPrint`/`SScan` convert.

### 7.5 RPC framing

The RPC wire format (`_Spec/Protocol/RPCProtocol.md`) wraps a BSQ payload:

```
magic 0xA7 | version | frame type | flags | request id | payload len (VUC) |
CRC type | compression | payload (BSQ) | trailer
```

The 16-byte fixed header is designed to fit one cache line together with the
first payload bytes. Request ids allow multiplexing; the CRC type selects the
integrity check (the 8-bit rolling hash is the cheap default). Map types in a
BSQ header use the 3-byte decomposed form from section 5.4.

### 7.6 Hashing

`Hash.hpp` provides prime constants and `THashPrime`, an FNV-style
multiply-xor hash (`hash = (hash ^ byte) * prime`). The 8-bit variant is the
BSQ rolling hash; the 32/64-bit variants are used by Table/Dic key lookup.
Hashing is for integrity and bucket selection, not authentication — the
password module uses SHA-256.

## 8. The Crabs Machine

### 8.1 The Crabs struct

`Crabs` (`Crabs.h`) is cache-line aligned and holds the entire machine:

| Field | Purpose |
|:------|:--------|
| `socket_bytes`, `header_bytes` | Layout of the BIn/BOut region after the header. |
| `stack_count`, `stack_total` | Operand stack depth and capacity (min 8). |
| `type`, `bytes_left`, `params_left` | Current scan state. |
| `num_states` | Depth of the state stack. |
| `epoch` | Unix timestamp (`TMC`) at machine creation. |
| `bin_state`, `bout_state`, `last_bin_state`, `last_byte` | Scanner FSMs. |
| `current_char` | Current Unicode code unit being scanned. |
| `hash` | Packed BSQ hash. |
| `timeout_us`, `last_time` | Stall detection. |
| `ctxt` | Plain Context Types remap word. |
| `result` | Result Op. |
| `header`, `header_start` | BSQ header being verified. |
| `operand`, `root` | Current Operand and root-scope Operand. |
| `args` | Argument slot for the running expression. |
| `slot` | Unpacking slot. |

Machine memory layout:

```
0x0 +-------------------------+
    |      Crabs struct       |
    |-------------------------|
    |   Stack of Operand**    |   (stack_total levels)
    |-------------------------|
    |      TBIn  socket       |
    |-------------------------|
    |      TBOut socket       |
    |-------------------------|
    |   Unpacked/args Slot    |
0xN +-------------------------+
```

`CrabsInit` takes the socket buffer, buffer size, stack count, root Operand,
an unpacked buffer, and the context word; it splits the buffer into equal
BIn/BOut ring halves (`bin_bout_bytes = (buffer_bytes - header - stack) >> 1`)
and wires the slots. `StdCrabs()` returns a machine inside a static 1 MiB
cache-line-aligned room — the zero-configuration default.

### 8.2 Operand and Op

An Operation is described by a constant `Op`:

```cpp
struct Op {
  const CHR* name;
  const DTB* in,        //< BSQ header, or a function-index marker
           * out;       //< result BSQ header
  const CHR* description;
  CHR pop,              //< index of the Pop operation
      close,            //< index of the Close operation
      default_op;       //< index of the Default operation
  const TBOut<ISC>* evaluation;  //< evaluated expression slot
};
```

The `in`/`out` pointers are overloaded: a small value (`<= CrabsParamsMax`)
is a function-index marker built with `OpFirst('A')`/`OpLast('Z')`, and a
real pointer is a BSQ header. The scanner discriminates by comparing
`IUW(params)` with `CrabsParamsMax`, so a group of operations is one Op with
a contiguous index range (`'A'`…`'Z'`) instead of 26 descriptors.

Dispatch goes through the Operand interface:

```cpp
class Operand {
 public:
  virtual const Op* Star(CHC index, Crabs* crabs) = 0;
};
```

Each Operand is a "star" in the expression algebra **A = A * B** (A is the
set of states, B the byte stream). `Star(index, crabs)` returns the Op for a
character, or nil. A Room, a Door, a Library, and the test `StarTest` all
implement the same three-line contract — the machine never knows what kind
of object it is talking to.

### 8.3 The scanner state machine

`CrabsScanBIn` is the heart of the machine. It walks the BIn ring one byte at
a time and runs a finite-state machine over `BInState`:

| State | Meaning |
|:------|:--------|
| `Address` | Reading an Op address/function index. |
| `PackedArgs` | Reading an argument header. |
| `PackedPOD` | Reading a fixed-size POD. |
| `PackedUTF8/16/32` | Reading a string. |
| `Varint` | Reading a variable-length integer. |
| `Obj` | Reading an object. |
| `VerifyingHash` | Checking the frame hash. |
| `HandlingError` | Error recovery. |
| `Disconnected` | Idle/no link. |
| `Ack` | Acknowledgement. |
| `Locked` | Const/read-only operation. |

The loop:

```
for each byte in the ring:
    append byte to the slot
    switch (bin_state):
      Address:
        hash = HashIUB(b, hash)
        if b == op->pop    -> Pop(), continue
        if b == op->close  -> Pop(), enter VerifyingHash
        op = operand->Star(b, nil)
        if op == nil       -> disconnect (invalid operand)
        if params is an Op -> push it, scan its header, recurse
        else               -> CrabsScanHeader(params)
```

Two invariants make it safe:

1. **The ring is the only input.** The scanner never dereferences a pointer
   that came from the stream; addresses resolve through Operand objects that
   were compiled into the program.
2. **Errors disconnect, never throw.** Every failure path ends in
   `CrabsError`/`CrabsForceDisconnect`, which records the error code and puts
   the machine in `Disconnected`. A malformed frame cannot corrupt unrelated
   state, and the machine can be reused.

Stall detection uses `timeout_us` and `ClockNow()`: a frame that stops
arriving is disconnected rather than held forever.

### 8.4 Ring buffers: BIn and BOut

Both sockets are the same four-pointer `Slot`:

```cpp
struct Slot {
  IUA* origin;  //< First byte of the ring.
  IUA* start;   //< Read head / start of valid data.
  IUA* stop;    //< Write head / end of valid data.
  IUA* end;     //< End of the ring.
};
```

The producer advances `stop`, the consumer advances `start`, and both wrap at
`end`. `BInAttach` aliases one BIn and one BOut over the same header and data
region so the read head of one is the write head of the other — a
single-producer/single-consumer lock-free pipe whose shared memory is
literally the ring. In a real deployment that region can live in shared
memory between processes; in tests it is a stack array.

The two-state rule: producers see free space between `start` and `stop`;
consumers see valid data between `start` and `stop`. `TSlotSpace` computes
space correctly for the full-ring case (`stop == end`), which is the classic
ring-buffer off-by-one.

### 8.5 Slot, Door, Wall, Floor, Room

The Chinese Room is assembled from five objects:

| Object | Header | Role |
|:-------|:-------|:-----|
| `Slot` | `AType.h` | A ring buffer socket (a message channel). |
| `TDoor` | `Door.hpp` | A group of slots leading to the same room: `bytes_`, `scan_total_`, `begin_`, a stack of slots. Minimum 128 bytes. |
| `TWall` | `Wall.hpp` | A word-aligned memory block (dynamic or fixed) that maps a `List` of operations: `ctx_`, `is_dynamic_`, `list_`. Minimum 512 bytes. |
| Floor | `TRoom` | The initial fixed wall, stored inline in the room. |
| `TRoom` | `Room.hpp` | The room: a `TDic` floor for named values, up to `WallCountMax` walls, and the `Main()` scan loop. |

`TRoom` is itself an Operand: its `Star()` resolves operations through the
floor dictionary and walls, or returns an invalid-op Error. `Main()` is the
round-robin loop that polls its doors, scans any ready BIn, executes
dispatched operations, and streams results to BOut — single-threaded, no
locks.

Doors are stored as *List items* inside the floor dictionary rather than as
embedded pointers in the room. That is the current design direction from
`_Spec/Crabs/ASCIIListChineseRoom.md`: the List and the machine are one
design, so a door is just a typed entry, and an operation can refer to a
tuple already on the List stack (including nested map values).

### 8.6 Round-robin RPC

The interprocess model is: two Rooms, each with a Door and a BIn (rx) and BOut
(tx), connected by a shared SPSC ring. Room A writes a BSQ frame to its BOut;
Room B's `Main()` sees the bytes, scans them, executes the operation, and
writes the result back through the other ring. No threads, no locks — just
two volatile single-word counters over one shared byte region. The seam test
`_Seams/17.Room.hxx` demonstrates this with two rooms and two opposing rings,
including wraparound.

This is the "JavaScript in C++" model: data-driven, single-threaded,
completion-signalled. A frame is complete when all its BSQ types are non-nil;
until then the scanner keeps accumulating bytes and the machine stays in its
current state.

### 8.7 Promises

`Crabs.h` exposes a promise API on top of the same machinery:

```cpp
Slot*      CrabsCreatePromise(Crabs*, TMC timestamp);
const Op*  CrabsResolvePromise(Crabs*, Slot*, void* value);
const Op*  CrabsRejectPromise(Crabs*, Slot*, void* error);
const Op*  CrabsThenPromise(Crabs*, Slot*, CHA* on_fulfilled);
const Op*  CrabsCatchPromise(Crabs*, Slot*, CHA* on_rejected);
IUW        CrabsReadPromiseState(TBIn*);   // 0=pending, 1=fulfilled, 2=rejected
const Op*  CrabsWritePromiseResult(TBOut*, Slot*);
```

A promise is a Slot carrying a state word plus a value; `Promise.h` defines
the state constants. Promises are just expressions with a well-known shape,
so they ride the ordinary scan/dispatch path.

### 8.8 Machine status (honest)

What is real today:

* `CrabsInit`, `CrabsScanBIn`, `Push`/`Pop`, `CrabsScanHeader`,
  `CrabsEnterState`/`CrabsExitState`, `CrabsResult`, `CrabsQuery`.
* BIn/BOut rings, `BInAttach`, `BOutWrite`, `BInRead`, hash verification.
* `TDoor`, `TWall`, `Slot` layout and init; `TRoom` floor/walls/`Main()`.
* Two-room round-robin RPC over SPSC rings (seam 17).
* Promise state words and read/write helpers.

What is a skeleton:

* `CrabsReset()` currently returns nil — the reset operation (the group
  inverse from the Group Automata theorem) is not implemented.
* `TDoor`/`TWall`/`TRoom` constructors do not yet wrap real rings into the
  full Chinese Room structure; the seam test exercises the rings directly,
  as its own comment says.
* The List/Room unification (doors as List items) is a direction, not a
  finished migration.

## 9. The Uniprinter

### 9.1 A printer is anything with `operator<<`

The Uniprinter is a template layer, not a class hierarchy. A "printer" is any
type that implements `operator<<` for the values being printed. Two concrete
printers exist:

* `TSPrinter<CHS, CHT, ISZ>` — prints into a string (start/stop bounds), the
  fast path used by formatting and tests.
* `ROut` — prints to stdout (`fputc` is the leaf), used by `_DROut` and the
  console.

and any user type can be added without touching the framework.

### 9.2 The `TPrint` family

`Uniprinter.hpp` defines the printing vocabulary as free functions that take
the printer first:

| Function | Purpose |
|:---------|:--------|
| `TPrint(p, value)` | Print any supported value. |
| `TPrintHex` / `TPrintBinary` | Radix variants. |
| `TPrintCenter` / `TPrintRight` | Fixed-width alignment. |
| `TPrintLine` / `TPrintLinef` | Horizontal rules. |
| `TPrintHeading` | Boxed heading. |
| `TPrintChars` / `TPrintIndent` | Repeated/indenting characters. |
| `TPrintAType` | Type word → `"<VT><SW><MT><MD><POD>"` text. |
| `TPrintValue` / `TPrintATypeValue` | `ATypeValue` → `Type:value`. |
| `TPrintPOD` / `TPrintPOD_NC` | POD with/without const. |
| `TPrintSizeCode` / `TPrintSizeCodef` | Size-code letters. |

The type-word printer uses the `TAType*` string tables (section 5.8), so
every type word has exactly one human-readable spelling.

### 9.3 The Puff integer algorithm

Converting an integer to decimal is usually a loop of `% 100` and `/ 100`.
Puff removes most of the divisions:

1. **Two-digit lookup.** `BinaryLUTDecimals()` is a table of 100 packed
   `IUB` pairs (`"00"`, `"01"`, …, `"99"`); two output bytes come from one
   load.
2. **Four-digit lookup.** `BinaryLUTDecimals4()` is a table of 10 000 packed
   `IUC` quads; four output bytes come from one load.
3. **Branchy digit count.** `STRLength()` and the `TSPrintUpTo8Digits` family
   select the digit count with shift comparisons against powers of ten
   (10, 100, 1024, 16384, …, 10 000 000) instead of a division loop, then
   emit the leading part directly.
4. **Eight-digit chunks.** Larger values split into 8-digit groups with one
   `uint32 / 10000` (or the compiler's reciprocal-multiply equivalent), each
   group printed by the four-digit LUT at two positions.
5. **Tight and fallback paths.** `TSPrintUnsignedUnchecked` writes up to 20
   digits (the 64-bit maximum) without bounds checks; when the socket is too
   small, `TSPrintUnsignedTightFallback` (`noinline`, cold) handles the tail
   with a checked loop. Smallest types get their own overloads so no
   promotion surprises occur.

The net effect is that the common cases (1–8 digits) execute no division at
all, and the long cases execute one division per eight digits rather than one
per two. `Puff.h` declares the LUT accessors (`Pow10_UI2/4/8`,
`BinaryLUTDecimals`, `BinaryLUTDecimals4`) and the `UI2DigitTotal = 5`,
`UI4DigitTotal = 9`, `UI8DigitTotal = 20` digit maxima; `Puff.hxx` holds the
tables.

### 9.4 Ryu for floating point

Floating-point output uses Ryu (`Ryu.h`/`Ryu.hpp`/`Ryu.hxx`): the
shortest-round-trip IEEE-754 algorithm, ported from Ulf Adams' C
implementation with the types mapped onto the ASCII Data Types. The entry
points are `TRyuF2S` (float) and `TRyuD2S` (double). `Puff.hpp` additionally
carries the Grisu2-style tables (`TDecimalFloat`, `IEEE754Pow10`,
`Pow10IntegralLUT`) used by the fixed-format paths. Shortest-round-trip means
`1e-7` prints as `"1e-07"` and round-trips exactly; the alternative
(digit-exact) would print noise.

### 9.5 Formatting objects

`Stringf.h`/`Stringf.hpp` provide small formatter structs consumed by
`operator<<`:

`Valuef`, `Hexf`, `Binaryf`, `Centerf`, `Rightf`, `Linef`, `Repeatf`,
`Headingf`, `Indentf`, `Sizef`, `Charsf`, `Stringf`, `ATypef`, `AValuef`,
`AErrorf`.

This is the `printf` replacement: `_DROut("value:" << Hexf(value))` is
type-safe, allocation-free, and streams through the same printer as
everything else. String formatting (`SPrint`, `SScan`, `TSScan`) lives beside
them.

### 9.6 Console I/O

`ROut` is the stdout printer with `operator<<`; its `Print(CHA)` overload is
the leaf that calls `fputc`. `RIn` is the console scanner (a small FSM over
stdin) with helpers such as `IsYesNo`. Both are seam-gated, so a bare-metal
build compiles them out.

### 9.7 Unicode model and known limits

`CHA`/`CHB`/`CHC` are UTF-8/16/32 code units and the printer is templated on
the character type, so all three encodings are printable. The console path
currently writes one byte per code unit, which is correct for `CHA` and lossy
for `CHB`/`CHC` (the high bytes are dropped). Wide-character console output
is a known gap, not an unsupported feature — the string printer is fully
width-generic.

## 10. Containers in Detail

### 10.1 Array and Stack

`TArray<T, ISZ>` is a length-prefixed contiguous block; `TArrayBytes(total)`
computes its size, and `ArrayCopy`/`ArrayFill`/`ArrayShiftUp`/`ArrayShiftDown`
are the `memcpy`/`memmove` replacements (word-at-a-time fill via `FillWord`).
`TStack` adds a `count`; push/pop operate on the tail and never move
elements. `TMatrix` adds `dimensions` and is laid out row-major.

### 10.2 Loom and List

A **Loom** is a contiguous block plus a Map of offsets into it — the
primitive behind variable-length heterogeneous storage. A **List** is the
canonical heterogeneous stack: items are `(offset, type)` pairs, items can
reference nested maps, and the scanner can iterate it round-robin. It is the
backing store for Books, Dictionaries, and (by design direction) the Room.

### 10.3 Map, Book, Table, Dictionary

* `TMap` — length-prefixed key/value pairs; linear or hashed lookup.
* `TBook` — a List whose index 0 is a Loom of keys; the data section starts
  at index 1.
* `TTable` — a Map plus a sorted hash map plus piles: a key hashes to an
  index, the index points at a pile of `(hash, offset, count)` entries, and
  `TTableHashesVerify` proves the hash map is sorted (a cheap corruption
  check).
* `TDic` — a List plus a Table; O(1) keyed access into heterogeneous data.

### 10.4 Set and Homotuples

`Set.hpp` provides a POD-type set over the Book machinery. `Homotuples.h`
declares the 57 fixed homogeneous tuples and `THomoT<T, N>`, which the
graphics and geometry code (occlusion, vectors) uses as plain POD.

### 10.5 String

`String.hpp` is the character Stack: a contiguous block with total/count,
plus the string operations used by the scanner (`SScan` reads a token,
`SPrint` writes one, `TSCompare` compares up to a delimiter). It is not
`std::string`: no growth heuristics, no SSO, no allocation on assignment.

## 11. Test Architecture: Seams

### 11.1 The ladder

Seam numbers are assigned topologically: a seam may use everything below it.
The release seam (24) is the full-tree pass.

| # | Seam | Module under test |
|:--|:-----|:------------------|
| 1 | `_CrabsCore` | Type system, config, errors. |
| 2 | `_CrabsIToS` | Integer to string (Puff). |
| 3 | `_CrabsFToS` | Float to string (Ryu, Grisu2). |
| 4 | `_CrabsUniprinter` | Printer framework, formatting. |
| 5 | `_CrabsClock` | Calendar/timestamps. |
| 6 | `_CrabsArray` | Array. |
| 7 | `_CrabsStack` | Stack. |
| 8 | `_CrabsString` | String. |
| 9 | `_CrabsRegEx` | Regex. |
| 10 | `_CrabsLoom` | Loom. |
| 11 | `_CrabsList` | List, B-Sequences. |
| 12 | `_CrabsBook` | Book, Set. |
| 13 | `_CrabsMap` | Map. |
| 14 | `_CrabsTable` | Table, hashing. |
| 15 | `_CrabsDictionary` | Dic. |
| 16 | `_CrabsOp` | Op/Operand, BIn/BOut. |
| 17 | `_CrabsRoom` | Room/Door/Wall, round-robin RPC. |
| 18 | `_CrabsMathCore` | Math wrappers. |
| 19 | `_CrabsRandom` | Random. |
| 20 | `_CrabsFile` | File I/O. |
| 21 | `_CrabsPromise` | Promises. |
| 22 | `_CrabsScript` | Script integration. |
| 23 | `_CrabsPassword` | SHA-256 password module. |
| 24 | `_CrabsRelease` | Full release pass. |

### 11.2 Gating

Every module is wrapped in `#if _Seam >= _CrabsX`; `_Seam` is defined once
(in `_Seams/_Seams.cpp`, or via `-DSEAM=<n>` for a per-seam debug build).
`_Seam == _CrabsX` selects `_Debug.h` (verbose, assertions on), otherwise
`_Release.h`. `_Undef.h` undefines the debug macros so they cannot leak
between modules.

`_Seams/_Seams.yaml` is the single source of truth for the seam table; the
generator (`SyncSeams.py`) regenerates the tables. This repository's `_Seams/`
tree is hand-maintained in the `CRTest` namespace with its own
`01.Core.hxx`…`24.Release.hxx` layout; keep the YAML table in sync with it.

### 11.3 The debug/release macro protocol

`_Debug.h` and `_Release.h` define the same names with different bodies:
`_DROut` (debug print), `_DAssert`, `_A` (always-on assert), `_DReturnT`,
`_DReturn`, and friends. Code reads identically in both builds; a release
build compiles the checks out. The release bodies still evaluate their
arguments exactly once, so switching builds cannot change semantics.

### 11.4 TTestTree

`Test.h`/`Test.hpp`/`Test.hxx` provide `TestCase` (`const CH* (*)(const CH*)`),
the `BRK`/`TBRK` breakpoint helpers, `Test`/`TestFail`/`TestWarn`/`TestEq`,
and `TTestTree<Seams...>`, which calls each seam's test function in order and
stops at the first failure. A seam test returns `nil` on success or a
human-readable string on failure; the runner prints the seam banner, the
failure, and a non-zero exit code. `_ATestBegin` marks the start of a test
body.

`_Seams/_Seams.cpp` is the single entry point: it defines the seam macros,
includes `_Package.hxx` and all `NN.Name.hxx` test files, and calls either
`Release(args)` (seam 24) or `TTestTree<...>(args)`.

### 11.5 Single-TU build

`_Seams/CMakeLists.txt` generates a one-line wrapper `.cpp` that `#include`s
the real `_Seams.cpp`, and adds it as the only source of the `Crabs`
executable (C++23, GNU extensions on). The header search path includes both
`_Seams/` (for the quoted seam includes) and the repository root (for
`<_Config.h>`). The root `Makefile` is a generated CMake artefact — do not
invoke it, and do not hand-roll the `g++` line.

## 12. Naming and Code Style

The style is Chimera+; the full tables are in `__ChimeraPlus.md`, and the
operative summary is in `AGENTS.md`.

* **Types** CamelCase; templates carry a `T` prefix (`TArray`, `TBIn`,
  `TRoom`); plain structs/classes/enums carry none.
* **Immutable members** UpperCamelCase; **mutable members**
  `lower_snake_case`; class members carry a trailing underscore (`slot_`,
  `list_`); **struct members** are `lower_snake_case` without one.
* **Functions** CamelCase; accessors may be `snake_case` (`count()`).
* **Macros** `_UpperCamelCase` (`_NilP`, `_CrabsRelease`, `_DROut`), never
  UPPER_SNAKE.
* **Namespace** is always `_`.
* **2-space indent**, K&R braces, 80 columns, Doxygen comments.
* **ASCII types** everywhere; `int`, `char`, `bool` are banned outside the
  config layer.

Files: `.h` declares, `.hpp` holds templates, `.hxx` implements (single TU).
Guards are `_Crabs<Name><Ext>`; copyright line 1; angle-bracket includes for
config, quotes for local.

## 13. Build and Verification

Toolchain (verified): `g++ 14.2.0`, `cmake 3.31.6`. `clang++` is not
installed on the dev box.

```
cmake -S _Seams -B <build-dir> -DCMAKE_BUILD_TYPE=Release
cmake --build <build-dir> -j8
<build-dir>/Crabs
```

Expected output: a seam banner followed by
`Unit tests completed successfully! (:-)+=<`, exit code 0.

Runtime sanity (catches recursion and stack overflow the plain build hides):

```
g++ -std=gnu++23 -x c++ -g -fsanitize=address -fno-omit-frame-pointer \
  -I _Seams -I . -o /tmp/crabs-asan _Seams/_Seams.cpp
ASAN_OPTIONS=detect_leaks=0 /tmp/crabs-asan
```

A `stack-overflow` backtrace means a function calls itself, directly or
through `operator<<`/`Print`.

## 14. Status, Gaps, and Open Questions

Design decisions that are settled:

* Errors are values; no exceptions in the core.
* One memory model (contiguous objects with size headers + RAMFactory).
* One TU per executable; seams gate both code and tests.
* Type words are runtime data; PODs are the wire vocabulary.
* The Room is state; the Floor is the first Wall; doors are List items.

Open items (deliberately not hidden):

1. **12-bit inline values vs the 13-bit void form.** The RFC still describes
   the void-value encoding (FPd/CHd/ISd, MOD bits). The Crabs specification
   moved to 12-bit inline unsigned/signed values in the type word and the
   exact tags are not yet reconciled with `Numbers.md` and the enum. Do not
   harden either encoding until this is decided.
2. **`CrabsReset` is a stub** (returns nil). The group-inverse reset from the
   Group Automata theorem is not implemented.
3. **Room constructors are skeletons.** `TDoor`/`TWall`/`TRoom` have layout
   and init, but the constructors that wrap real rings into a full Chinese
   Room are a follow-on; the seam-17 test exercises rings directly.
4. **List/Room unification is in progress.** The design direction (doors as
   List items, one scanner for nested maps) is agreed; the migration is not
   complete.
5. **Global arbitrary-width types (GWA…GWL)** are in the RFC; the current
   implementation has Plain Context Types instead.
6. **Wide console output** (`CHB`/`CHC`) is lossy; the string printer is not.
7. **Extended block types** are reserved but not scanned or serialized.
8. **Documentation drift:** the `_FPD` comment in `_ConfigHeader.h` says 15;
   the canonical table (`Types.md`, `TATypePODs`) says 12. The table is
   right. Several `#endif` comments in older files are unreliable; trace
   nesting from the `#if` stack.
9. **Protocol-level specs not implemented here:** Universal Addressing
   (`UIP`, polar routing), DNS (`LDNSA`), and the encryption envelope are
   RFC documents (`_Spec/Addressing`, `_Spec/DNS`, `_Spec/Protocol/Encryption
   .md`); the C++ tree implements `Address.h` packing helpers and the BSQ/RPC
   framing, not the network services.
10. **Ryu provenance.** `Ryu.h` documents the upstream dual license and the
    files keep the algorithm verbatim; a future review should confirm the
    in-tree copy and attribution before external distribution.

## 15. File Map

| Area | Files |
|:-----|:------|
| Config | `_Config.h`, `_ConfigHeader.h`, `_ConfigDefault.h`, `_ConfigFooter.h`, `_Undef.h`, `_Package.hxx` |
| Types | `AType.h`, `AType.hpp`, `AType.hxx`, `Homotuples.h`, `Homotuples.hpp`, `Binary.hpp` |
| Memory | `Autoject.h`, `Autoject.hpp`, `Autoject.hxx`, `Address.h` |
| Containers | `Array.*`, `Stack.hpp`, `Matrix.hpp`, `List.hpp`, `Loom.hpp`, `Map.hpp`, `Book.hpp`, `Table.hpp`, `Dic.hpp`, `Set.hpp`, `String.hpp` |
| Printing | `Uniprinter.hpp`, `Puff.*`, `Ryu.*`, `Stringf.*`, `ROut.*`, `RIn.*` |
| Serialization | `BSeq.*`, `BIn.*`, `BOut.*`, `Varint.hpp`, `Hash.hpp` |
| Machine | `Op.*`, `Operand.*`, `Slot.*`, `Door.hpp`, `Wall.hpp`, `Room.hpp`, `Crabs.*`, `Promise.*`, `Library.hpp`, `Args.h` |
| Utilities | `Clock.*`, `Math.*`, `Random.*`, `Regex.hpp`, `File.*`, `BigInt.*`, `Password.*`, `MorseCode.hxx`, `Occlusion.h`, `Language.h`, `Mirror.h`, `Error.*`, `Test.*` |
| Tests | `_Seams/_Seams.cpp`, `_Seams/_Seams.yaml`, `_Seams/NN.*.hxx`, `_Seams/CMakeLists.txt` |
| Spec | `_Spec/Overview`, `_Spec/Data` (+ `MapTypes`), `_Spec/Protocol`, `_Spec/Crabs`, `_Spec/Addressing`, `_Spec/DNS` |

## 16. Further Reading

* `_Spec/Data/Types.md` — the POD table and type-word bit patterns.
* `_Spec/Data/BSequences.md` — BSQ headers and the RPC wire format.
* `_Spec/Crabs/ASCIIListChineseRoom.md` — the Room design and unification.
* `_Spec/Protocol/RPCProtocol.md` — frames, QoS, envelopes, map decomposition.
* `_Spec/Protocol/GroupAutomata.md` — why the machine is a group.
* `AGENTS.md` — build, style, and hard-won pitfalls.
* `__ChimeraPlus.md` — the full naming grammar.
