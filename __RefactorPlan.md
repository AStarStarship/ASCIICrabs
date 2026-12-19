# __RefactorPlan — ASCIICrabs memory model vs Fil-C (2026-12-10)

Status: PLAN (mull over; execute nothing yet). Author: low-level engineer.
Source reviewed: `~/3P/fil-c/` (Filip Pizlo's memory-safe C/C++), specifically
`invisicap.txt`, `Manifesto.md`, `filc/include/stdfil.h`, and the runtime
implementation in `libpas/src/libpas/filc_runtime.{h,c}`.
Baseline: `cmake -S _Seams -B build/crabs && cmake --build build/crabs` is green;
`./build/crabs/Crabs` prints "Unit tests completed successfully! (:-)+=<".

---

## 1. What Fil-C actually does (the parts worth stealing)

Every allocation has a 16-byte header immediately *before* the payload:

    struct filc_object {
        void* upper;      /* end of payload */
        uintptr_t aux;    /* 16 flag bits + 48-bit ptr to the aux array */
    };

Every pointer in flight carries `{ void* ptr; void* lower; }`. Given `lower`
(which points at the tail of the header, i.e. the payload base), the object is
recovered as `((filc_object*)lower) - 1`. So **a pointer can recover its own
bounds without trusting any separately-stored handle.**

An access check is (filc_runtime.h:3376):

    if (!filc_ptr_lower(ptr)) fail;
    if (!aligned(ptr, size)) fail;
    if (write && readonly) fail;
    return ptr >= object->lower && ptr < object->upper;

Freeing does not immediately reclaim memory. It sets `upper = lower` and a
FREE flag — the "free singleton" — so **a dangling pointer traps on the bounds
check instead of reading freed memory** (stdfil.h:139-162).

Pointer-holding objects get an "aux" array, same size as the payload, lazily
allocated on the first pointer store. Non-null aux entries are capabilities;
that gives the collector a precise root map with **no compile-time type
metadata**. Integer-only objects pay **zero** aux bytes. Pointer reads/writes
do the extra aux bookkeeping (filc_runtime.h:3456+).

Atomic pointer fields get lazily-created 128-bit "atomic boxes"
(`struct filc_atomic_box { filc_ptr ptr; }`). Not relevant to ASCIICrabs today
(single-threaded), but relevant if the Slot/RPC merger ever grows threads.

Specials (function pointers, thread handles, jmp_bufs) have `size = 0` so they
can never be read or written as data, only called/used through their own API.
**A function pointer is not a data pointer.**

Header comment worth quoting (filc_runtime.h:402): storing `upper` instead of
`size` costs one more branch but removes a data dependency ("more branches with
fewer data dependencies is faster").

## 2. What ASCIICrabs does today

    struct Autoject { IUW* origin; RAMFactory ram; };
    typedef IUW* (*RAMFactory)(IUW* origin, ISW bytes);

Memory at `origin` starts with a `Class` header (e.g. `TArray { ISZ total; }`),
then the payload. `ram` is a *per-object function pointer* that is overloaded
for three operations: `(nil, 0)` returns the owning variant, `(nil, n)`
allocates, `(buf, RAMFactoryDelete)` frees. Growth is manual
(`Clone` + `ArrayCopy` + `Delete`).

The architectural difference in one line:

    Fil-C  : provenance lives in the header   -> one source of truth.
    Crabs  : allocation policy lives in the handle (a fn pointer) -> can desync.

Both are 2 words per object, but Fil-C's second word carries the capability map
and therefore is not pure overhead.

## 3. Verified gaps (probe TUs, `_CrabsRelease`, GCC 13 / C++23)

1. **No bounds checking.** `Array::Get` promises "-1 if out of bounds" in its
   Doxygen and then does `return Begin()[index];` (Array.hpp:652).
   `operator[]` (Array.hpp:674) is identical. OOB is silent or a SIGSEGV.

2. **`AArray(n)` is off by a factor of 8.** `AArray(ISZ total)` passes
   `TArrayBytes<ARY_P>(total)` (bytes) into a ctor that stores the value as the
   element count. Verified: `AArray<ISW,ISW> a(4)` reports `Total() == 40`.

3. **Provenance desync -> `delete[]` on a stack address.** `Autobuffer::Init`
   (Autoject.hpp:324) keeps the stack BUF whenever `!IsError(buffer)` and only
   allocates when the buffer is nil; it never reallocates when the requested
   size exceeds BUF capacity, and it keeps the caller's `ram` even though the
   buffer stayed on the stack. Verified with ASan:
   "attempting free on address which was not malloc()-ed", stack frame of
   `AArray<long,long,32l,...>`. The stack case also silently overruns the BUF.

4. **Free leaves no tombstone.** After `Delete(ajt)`, a copied `T*` (from
   `Begin()`/`TObjectStart`) reads freed heap memory. Verified with ASan:
   heap-use-after-free. Nothing in the type system knows the pointer is stale.

5. **The header is writable and trusted.** `TSizeSet<ISW>(raw, 1LL<<40)` makes
   `Total()` report 2^40; indistinguishable from a real allocation. Verified.

6. **The growth path is dead code that does not compile.** `TArray` has only
   `total` (AType.hpp:29), but `Clone(ARY*)` (Array.hpp:577) and
   `Resize(total,count_start,count_stop)` (Array.hpp:643) reference `->count`;
   instantiating `Resize(64,64)` fails with "no member named 'count'".
   `Autobuffer::Grow` (Autoject.hpp:432) calls `TSizeBytes<ISZ>(...)` with one
   template arg where three are required. So the dynamic-array story is
   completely unexercised by the seam tree.

7. (documentation) `ObjectFactoryStack` and `ObjectFactoryHeap` both call
   `new IUW[...]`, and the header comments describe the opposite of the
   behavior. The real distinction is allocate-on-demand vs own-and-free, and
   one function is overloaded for alloc/query/free.

## 4. Recommendations, lowest risk first

### Tier 0 — no layout change, do now (bug-fix sized)
- `Autobuffer::Init`: reallocate when `size > BUF capacity`; set `ajt_.ram`
  from the buffer's *actual* provenance, never from the argument.
- `Delete`: poison the header before calling the factory (write size/upper so
  every bounds check fails). Fil-C's free singleton, in miniature, with no
  collector.
- `Array::Get` / `operator[]`: add the bounds check the docs already promise;
  keep `_NC` variants unchecked for the hot path.
- Fix or delete the non-compiling `Clone`/`Resize`/`Grow` path (gap 6); a dead
  grow path is worse than no grow path because it looks like a feature.

### Tier 1 — the model change (bounds in the header, not the handle)
- Header becomes `{ void* upper; uintptr_t flags; }` (or `total` + `upper`).
  Check: `p >= origin + sizeof(Class) && p < upper` — two compares, no
  dependency chain.
- Provenance moves into header flags (`Global|Heap|Stack|Mmap|Free`), mirroring
  `FILC_OBJECT_FLAG_*`. `ram` stops travelling with the pointer, which is the
  root cause of gap 3. `Autoject` can then shrink toward one word.
- Add `Lower()`/`Upper()` accessors (Fil-C `zgetlower`/`zgetupper`) so any
  interior pointer recovers its bound. Prerequisite for a `Span`/slice type and
  for `String` substrings that are actually safe.

### Tier 2 — only if a collector is ever wanted
- Lazily-allocated pointer bitmap for containers of pointer-bearing `T`
  (1/64 instead of Fil-C's 1/1 aux). This is the missing piece for any precise,
  moving GC in a template-only library: it removes the need for compile-time
  type metadata.

### Tier 3 — control-flow hardening
- Replace the raw `RAMFactory` fn-pointer with an enum index into a global
  factory table (Fil-C "specials" idea: function pointers are not data), so a
  corrupted handle is not an indirect call. Also shrinks the handle.

### Explicitly NOT recommended
- Fil-C's 16-byte in-flight fat pointers (two registers per pointer) and
  MonoCaps' 1-byte-per-16 shadow. ASCIICrabs is its own language with no C-ABI
  compatibility requirement, so header-derived bounds buy the same safety at
  pointer-size cost rather than 2x.
- Atomic boxes: single-threaded design. Revisit with the Slot/RPC merger.

## 5. Open questions for the Captain
- Does `TArray` want a `count` field (used-but-missing) or is `total` the whole
  truth and those call sites are stale renames?
- Is `Autoject` allowed to change layout (it is the ABI boundary the DLL/EXE
  story in Autoject.h is built on)? Tier 1 is a breaking change there; Tier 0
  is not.
- Is a collector on the roadmap at all? If no, Tier 2 is pure speculation and
  should stay in this doc.

---

## 6. IMPLEMENTED (Tier 0 complete, 2026-12-10)

All of Tier 0 plus the allocator-provenance repair is in the tree and verified.
No ASCII data type changed width; no public signature was removed.

### `Autoject.hpp`
- `Delete`: tombstones the size word before handing the buffer to the factory,
  so a stale pointer or copied Autoject sees an empty object. Honest limit: with
  `delete[]` the block returns to the allocator immediately, so the tombstone is
  only reliably observable while the memory is still ours (the stack-BUF case)
  or with an allocator that does not scribble on free. A hard guarantee needs
  object retention (arena/GC) — that is Tier 2, not this change.
- `Autobuffer::Init`: allocates when the request exceeds the stack BUF capacity
  (previously it only allocated when the buffer was nil, so a too-large request
  silently overran the BUF). The factory stored in the Autoject is now chosen
  from where the memory actually came from: a buffer that stayed on the stack
  gets the non-owning `TObjectFactory<ISZ>::Stack` (free is a no-op), an
  allocated buffer gets `RAMFactoryHeap(ram)`. This is the root-cause fix for
  the `delete[]`-on-a-stack-address bug.

### `Array.hpp`
- `AArray(ISZ total)` and the item constructors pass ELEMENTS to the buffer
  (they passed bytes, so `AArray(4)` reported `Total() == 40`).
- `Begin()` offsets by `sizeof(ARY)`. It used `sizeof(Class)`, and `Class`
  defaults to `Nil` (1 byte) while the Autobuffer header is `ARY` (8 bytes), so
  every element access was 7 bytes into the header and misaligned. This was a
  silent corruption bug, not just an alignment warning.
- `Get(index)` is bounds-checked (returns `T()`, asserts in debug); `Contains`
  polarity fixed (it returned true for addresses OUTSIDE the array);
  `operator[]` clamps out-of-range indices to a single shared sink and asserts
  in debug, so a bad index can no longer touch foreign memory.
- Growth path repaired and compiled for the first time: `Clone` no longer
  references the nonexistent `TArray::count`, copies from an element (not byte)
  offset, actually sets `dest.origin`/`dest.ram` (callers always saw `_NilP`
  before), and zero-fills the new buffer like Fil-C does at allocation.
  `Resize(ISZ)` no longer deletes the buffer it just allocated; `Resize(t,c,c)`
  frees the OLD buffer before swapping and no longer needs defaults (the two
  overloads were both viable for one argument, so every call was ambiguous).

### `_Seams/06.Array.hxx`
New `Testing AArray memory model...` block covering: element-vs-byte sizing,
payload alignment, a stack BUF with a heap factory (delete[] regression),
growth past the BUF preserving data and zero-filling, and release-only clamp
checks. Note that at `_CrabsRelease` the seam tree only *compiles* test
functions — `main` runs `Release()`, not `TTestTree`. To execute them, call
`CRTest::Array(_NilP)` from a probe TU at the Release seam.

### Verification
- `cmake --build build/crabs` clean; `./build/crabs/Crabs` -> "Unit tests
  completed successfully! (:-)+=<".
- `CRTest::Array(_NilP)` executed under ASan+UBSan with assertions active:
  exit 0, no reports.
- Grow scenario under ASan+UBSan with leak detection ON: 8 -> 200 -> 400
  elements, data preserved, new space zeroed, shrink a no-op, zero leaks.

### Still open (Tier 1 and up — needs a decision)
- Tier 1 moves bounds into the header (`upper` + flags) and is a LAYOUT change
  for every ASCII container. It is the right next step but it is the breaking
  one; it should be a deliberate, separately verified refactor.
- `TStackContains` (Stack.hpp:385) uses `stack->size_array`, which `TStack`
  does not have — same class of stale-member bug as `TArray::count`. Not
  touched; flagged for the same repair.
