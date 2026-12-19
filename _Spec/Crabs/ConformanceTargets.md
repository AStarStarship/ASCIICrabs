Status: Draft
Reconciled: 2026-12-13

# Conformance Targets

The existing capability names distinguish a **Script Automaton** from a
**Crabs / Group Automata** target. They describe what a target supports; the
names alone do not certify an implementation or prove a mathematical theorem.

## Script Automaton

A target supports its declared SCRIPT operation, data-format, and transport
subset without requiring the full Crabs machine. It must state that subset
and test its argument decoding, bounds, errors, and recovery. Lack of Crabs
support is not by itself a certification procedure.

## Crabs / Group Automata

A Crabs target supports the unified ASCII List stack and expression machinery
specified in [ASCII List Chinese Room](ASCIIListChineseRoom.md). Its verification
must exercise the actual machine, not only an isolated BIn/BOut pair:

1. Construct the machine over a fixed Wall and run with dynamic memory disabled.
2. Store and access heterogeneous type-value tuples through the List stack.
3. Distinguish C0 expression controls from typed argument data.
4. Interpret nested map values and call operations referencing stored data.
5. Install and address a Door, pass messages through its actual Slots, and
   verify the owning Room receives and processes them.
6. Verify scope closure and the specified persistent-data effects of cancel,
   clear, and reset.
7. Exercise capacity failures, malformed input, invalid references, and
   bounded recovery without corrupting existing storage.

Optional dynamic growth, Portal backends, concurrency, IPC, and authentication
need separate declared capabilities and appropriate tests. Their presence in
a header or constructor is not proof of working behavior.

## Evidence and current limitations

[_Seams/15.CrabsOp.hxx](../../_Seams/15.CrabsOp.hxx) initializes and scans the
legacy machine; its POD ring regressions cover a narrower boundary.
[_Seams/16.Room.hxx](../../_Seams/16.Room.hxx) constructs Room objects but still
passes messages through a separate raw ring. Neither establishes the full
unified List/Door integration or concurrent IPC conformance.

Documentation consistency checks are not runtime tests. A conformance report
must identify the implementation, build/configuration, platform, test paths,
observed results, and unsupported capabilities. Reset behavior must be tested
as specified, not called an identity or an inverse as a substitute for evidence.
No formal certification process is defined by this page.

## Single-translation-unit seam table

Each artifact owns exactly one `SeamTable.h` that defines every `_SeamN` index it
uses, and each world owns one `_Seams.cpp` that includes its `_Seams.hxx` rollup.
Two rules follow, and both are enforced by build:

1. A build product must not carry a private copy of the seam numbers. The generated
   per-target entry translation unit reads the numbers from `SeamTable.h`; a
   duplicated `#define _iGeekXCore N` block in a generated `.cpp` is a defect,
   because it silently drifts when the table changes.
2. A per-world `_Seams.cpp` is a shim, not a second implementation. It includes
   `_Seams/<World>/_Seams.hxx` and nothing else of substance.

## Hard-fail result reporting

`TestFailures()` returning non-zero must fail the process (exit code 1), not just
print. `SeamResult` aggregates the count. A seam test that prints `FAIL` and
returns 0 is not a test; it is a log line.

## Mandatory falsification probes

Every conformance suite must include at least one probe that is supposed to fail:

- `_DCheck(false)` must exit 1.
- `_DCheck(true)` must exit 0.
- A deliberately out-of-range index must be rejected with the documented error
  code rather than silently clamped.

A suite that has never been observed to fail has not been observed to test
anything. Passing a focused check is not whole-suite acceptance.
