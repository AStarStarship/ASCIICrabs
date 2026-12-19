# Agent Rules for Crabs (ASCIICrabs)

ASCIICrabs is the dependency-free base of the stack: the ASCII Data Type system,
the SCRIPT seam machine, the Uniprinter, and the containers (`Array`, `List`,
`Stack`, `Map`, `String`) that replace the C++ standard library. CrabsTK is built
on this package; iGeek is built on both. Nothing here may depend on anything
outside the three.

## Dependencies — in-house, C++ only

**Hard rule: C++, ASCIICrabs, CrabsTK and iGeek only.** No exception for
convenience, for a compelling demo, for a library "everyone uses", or for a
dependency something else already pulls in. Third-party code is admitted only
when 100% required by hardware or toolchain, with the Captain's sign-off, and
isolated so it can be swapped.

- No package managers (pip, npm, cargo, vcpkg, Conan, FetchContent), no vendored
  copies, no header-only libraries. The build must compile with no network.
- Missing capability: implement it here, in the module that owns the concept,
  and expose it through the existing seam structure. Never import it.
- Sanctioned standard headers, do not widen them: `<cstdio>` is the leaf for
  `_ROut` console output, and `Random.hxx` keeps `<random>`, `<cstdlib>`,
  `<cmath>` above `namespace _ {`. Everything else is replaced by Crabs
  containers and the `CHA`/`ISC`/`FPC`-style types.

## 1. Build, Lint, and Test Commands

Toolchain on the dev box (verified 2026-12-12): `g++ 14.2.0`, `cmake 3.31.6`,
80 logical / 40 physical cores. `clang++` is **not installed** — do not write
instructions that assume it.

### Build (canonical)

```
cmake -S _Seams -B <build-dir> -DCMAKE_BUILD_TYPE=Release
cmake --build <build-dir> -j8
```

- Target and binary: `Crabs` at `<build-dir>/Crabs`.
- Verified: configures in ~1 s; compiles with `-Wpointer-arith` warnings from
  `Array.hpp` (`void*` arithmetic) that are non-fatal, and links.
- The repo-root `Makefile` is a generated CMake artifact. Do not invoke it and do
  not hand-roll the `g++` line — the CMake target wires the single-TU rule
  correctly (one generated `.cpp` wrapper = one `.exe`).

### Test

```
<build-dir>/Crabs
```

- Verified output: a `Testing Release` banner followed by
  `Unit tests completed successfully! (:-)+=<`, exit 0.
- Seam selection lives in `_Seams/_Config.h` (`#define _Seam _CrabsRelease`,
  verified). The release seam is where every seam test function exists. Lower
  seams are debug-only slices; if one cannot link a `TTestTree` entry, that is
  expected.

### Runtime sanity (catches recursion/overflow the plain build hides)

```
g++ -std=gnu++23 -x c++ -g -fsanitize=address -fno-omit-frame-pointer \
  -I _Seams -I . -o /tmp/crabs-asan _Seams/_Seams.cpp
ASAN_OPTIONS=detect_leaks=0 /tmp/crabs-asan
```

A `stack-overflow` backtrace means a function calls itself (directly or through
`operator<<`/`Print`). This is how the `_ROut` `Print`/`operator<<` mutual
recursion was caught.

### Lint / Standards

No automated linter is configured. `_Seams/_Seams.cpp` and `_Seams/*/_Seams.cpp`
are generated — never edit them by hand.

## 2. Code Style & Conventions

All Crabs code uses Chimera formatting: immutable members UpperCamelCase, mutable
members lower_snake_case, 2-space indent, root namespace not indented, opening
curly bracket inline, 80-character lines except single-line Doxygen description
tags.

### General Philosophy

- **ASCII Data Types:** custom types from `_Spec/Data` and `AType.h` instead of
  `int`, `bool`, `char`. `CHA`/`CHB`/`CHC`/`CHR` are char8/16/32/default,
  `ISC` is `int32_t`, `ISN` is platform `int`, `IUD`/`IUE`/`IUW` are unsigned
  64/128/word, `FPC`/`FPD`/`FPE` are float32/double64/extended, `BOL` is bool,
  `PTR` is a pointer.
- **Minimal Standard Library:** see the dependency section. Use `Array`, `List`,
  `Stack`, `String`; never `<string>`, `<vector>`, `<iostream>`.
- **Crabs Module Format:** `.h` declares, `.hpp` holds template code, `.hxx`
  holds implementation (single translation unit).

### Naming Conventions

- **Types:** CamelCase (`MyExcitingClass`, `UrlTable`).
- **Variables:** snake_case (`my_local_variable`, `num_errors`).
- **Class members:** snake_case with trailing underscore (`table_name_`).
- **Struct members:** snake_case without trailing underscore (`name`).
- **Constants / globals:** CamelCase.
- **Functions:** CamelCase (`StartRpc()`); accessors may be snake_case
  (`count()`).
- **Namespaces:** `namespace _`, single shared namespace.
- **Macros:** `_UpperCamelCase` — leading underscore plus CamelCase
  (`_CrabsRelease`, `_NilP`). UPPER_SNAKE macros are **not** used in this tree:
  verified 2026-12-12, `_Crabs*` seam macros appear in 124 files, `CRABS_*`
  UPPER_SNAKE survives only in include guards.

### Formatting

- 2-space indent, K&R braces attached to the line.
- 80 characters, be reasonable.
- Pointer/reference attached to type: `CHA* text`.
- Space between control keyword and parenthesis; `else` on the closing-brace line.
- `_DAssert()`, `_DROut()`, `_DReturnT(type, val)` for debug/assert/return.
- `_NilP` is the null pointer. `NILP` and `D_COUT` were removed — verified
  2026-12-12: `_NilP` in 45 files, `NILP` in 0; `_DROut` in 33 files, `D_COUT`
  in 0. Docs or code that still spell the old names are wrong.
- `alignas(ACPUCacheLineSize)` for hot structs.
- Doxygen `/** @param @return @pre @link @see @code */` comments.

### File Structure

- Do not create files without approval — each file has one specific purpose.
- Headers `.h`, templates `.hpp`, implementation `.hxx`.
- Guards: `#ifndef Crabs_<NAME>_H` style.
- Copyright `// Copyright AStarship <https://astarship.net>.` on line 1 plus one
  blank line.
- `""` for local includes, `<>` for system/config includes (`#include <_Config.h>`).

### Error Handling

No exceptions. Error codes or assertions (`IsError`). `TBRK()` for breakpoints;
prefer seam tests over logging.

### Classes

- Constructors do no work that can fail; use `Init()`.
- Mark single-argument constructors `explicit`.
- Declare or delete copy/move (`= default`, `= delete`).
- `struct` only for passive data; `class` otherwise (private data, trailing `_`).
- Public inheritance only; composition preferred.

### Autojects and RAMFactory

An **Autoject** is an "Automatic Object" — a pointer (`origin`) plus a memory
function (`ram`). **RAMFactory** is `IUW* (*RAMFactory)(IUW* origin, ISW bytes)`
used to allocate, resize or delete. Seam injection swaps the factory or the
buffer to isolate components under test.

## 3. Important Directories

- `_Seams/` — seam test suites and the canonical `CMakeLists.txt`.
- `_Seams/_Config.h` — active seam.
- `_Spec/Data/` — the ASCII Data Type specification and type docs.
- `_Config.h`, `_ConfigHeader.h`, `_ConfigFooter.h` — types and platform config.
- `_Undef.h`, `_Release.h`, `_Debug.h` — seam include leaves.

## 4. AI Behavior Rules

- **Verify before implement:** read the relevant header and `__ChimeraPlus.md`
  before inventing a name or a structure.
- **Mimic context:** project types (`CHA`, `ISC`, `FPC`), not `int`/`char`/`float`.
- **Seam tests:** new functionality gets a case in the matching `_Seams/NN.*.hxx`.
- **Minimal changes:** remove before you add. No drive-by refactors or renames —
  the user does bulk renames himself.
- **Do not touch git.** Read-only inspection only; the user commits.
- **Do not edit generated `_Seams.cpp` files** to change seams; change the seam
  in `_Seams/_Config.h`.

## 5. Hard-Won Pitfalls (autocomplete-refactor damage, 2026-11)

- **Include-guard collisions:** a `.hpp` uses its OWN guard (`_Crabs<Name>HPP`),
  never its sibling `.hxx` guard. `Puff.hpp` used `_CrabsPuffHXX` and silently
  skipped the impl when included first.
- **Stray `#else` / dropped `}` / mis-nested `#if`:** autocomplete inserts stray
  `#else`, drops function-body `}` (hundreds of "definition not in namespace
  enclosing" errors), and corrupts constructor init lists. Diagnose with a real
  brace tokenizer on `g++ -E` output, not a regex.
- **`namespace _` opened inside a seam gate must close in the same gate.**
- **`_ROut` print recursion:** `_ROut::Print(CHA/CHB/CHC)` is the LEAF (`fputc` to
  stdout). Never write `_ROut << item` inside a `Print` body.
- **Cross-seam type dependency:** if a lower-seam file needs a type from a
  higher-seam header, gate the consumer on that seam — do not pull the type down.
- **Float print is `_CrabsFToS` (seam 3); the float stop-pointer is
  `_CrabsUniprinter` (seam 4).** Core-seam code touching either must be gated.
- **`#endif` comments are LIES** — trace real `#if` nesting with a stack.

## Style reference

The full naming and boilerplate tables live in `__ChimeraPlus.md`; section 2
above is the operative summary for this tree (notably: `_UpperCamelCase` macros
and `_NilP`, not `UPPER_SNAKE`/`NILP`).

## Git Protocol

- **Do NOT undelete files from git.** A deleted or renamed file was removed on
  purpose. Fix the current files in place; no `git checkout --`, `git restore`,
  `git show <ref>:<path>` written back to disk, or `git revert` to restore a path.
- **Only `master-agent` and the Captain may modify git.** No commits, adds,
  pushes, resets, rebases, merges, `git rm`, branch creation, force-pushes or PR
  changes. Read-only inspection (`status`, `log`, `diff`, `show`, `ls-files`) is
  open to anyone.

## Definition of done

A change is done when `<build-dir>/Crabs` prints
`Unit tests completed successfully! (:-)+=<` with exit 0, after a clean configure
of a separate build tree. Report the commands you ran and the exit codes.

## Publishing boundary — public repo

This repository is public. Do **not** write private research, product or
programme names into it: not in `AGENT_PLAN.md`, not in a design doc, not in a
comment, a test name, a target name or a commit message. Describe behaviour in
its own terms ("learned autopilot", "settle model", "metric") and never by the
name of the internal project it came from, because a name in a public file is
the disclosure — a reader learns what we are building and where to look.

The authoritative term list is outside the tree, at
`~/.config/igeek-ipsweep/tokens.txt`, and is used by `Tools/ip_sweep.py`. Never
copy that list into a repository, an issue, or a chat transcript. When a term is
needed in a commit message or an issue title, refer to "the private programme"
and say no more.

If a private name is already committed, removing it later does not unpublish it:
the path and the text remain fetchable from history. Report it to the Captain
rather than trying to scrub it quietly.
