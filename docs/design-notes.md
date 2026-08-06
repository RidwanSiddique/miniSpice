# MiniSPICE design notes

Written for another engineer picking this up. It records the decisions that are
not obvious from the code, and the ones that were made for the sake of layers
that do not exist yet.

## Goals

1. Be a real simulator, not a demo. Correct answers on circuits you can check by
   hand, and clear failures on circuits that have no answer.
2. Grow by addition. Each layer should extend the codebase, not rewrite it.
3. Stay dependency-free. `git clone && cmake && ctest` on any machine with a
   C++17 compiler, offline.

Goal 2 is the one that shapes everything below.

## Decision: devices stamp; they do not solve

`Device::stamp(MnaSystem&) const` is the entire device interface. A device is
handed the system and adds its own contribution. It does not know the storage
format, the solver, or the other devices.

**Why:** it is the seam that makes both of the big later changes cheap.

- Layer 2 adds a diode and a MOSFET. Both are new classes; no existing device
  changes. Nonlinear devices will additionally need a `loadLinearised(x)` hook
  so Newton–Raphson can restamp at the current operating point — that is a new
  virtual, not a redesign.
- Layer 3 replaces dense storage with CSR. `Matrix` and `MnaSystem` change;
  every device compiles untouched, because none of them ever indexed the matrix
  directly.

**Cost:** a virtual call per device per stamp. At Layer 1 scale this is noise.
If profiling in Layer 3 shows it is not, the fix is to group devices by type and
stamp each homogeneous batch in a tight loop, which keeps the interface and
recovers the inlining. Measure before doing it.

## Decision: ground is a sentinel, not row zero

`kGroundNode` is `SIZE_MAX`. Ground gets no matrix row and no column.

The alternative — giving ground row 0 and then deleting it, or pinning it with a
`1` on the diagonal — either needs an index shift everywhere or leaves a
redundant equation in the system. The sentinel puts the check in exactly one
place: `MnaSystem::addToMatrix` and `addToRhs` drop writes that touch it, so no
device has to remember.

**Trade-off:** the check costs a branch on every stamp write. In the sparse
version it will fold into the index lookup that has to happen anyway.

## Decision: branch unknowns are assigned at insertion time

`Circuit::addDevice` asks each device for `extraUnknownCount()` and hands out
branch indices in netlist order. The device stores its own index.

This keeps the matrix layout deterministic, which is what makes the
golden-matrix tests in `test_devices.cpp` reproducible. When Layer 3 introduces
fill-reducing reordering, that permutation applies to the *assembled* matrix and
this assignment stays as it is — the two orderings are deliberately separate
concerns.

## Decision: dense LU with partial pivoting, hand-written

Eigen would have been three lines. Writing it out is worth more here:

- Partial pivoting is not optional for MNA. Every voltage-source constraint row
  has a structural zero on the diagonal, so an unpivoted factorisation divides
  by zero on the first circuit anyone simulates. Discovering that in your own
  code teaches it permanently.
- Layer 3 replaces this with a sparse LU. Having written the dense one, the
  sparse version is a change of data structure rather than a new algorithm.
- `LuDecomposition` is exposed as an object rather than hidden behind a
  one-shot `solve(A, b)` because Layer 2 factors once per Newton iteration and
  substitutes repeatedly. Getting that shape right now avoids an API change
  later.

L and U share one matrix in the LAPACK packed layout: `U` in the upper triangle
including the diagonal, `L`'s multipliers in the strict lower triangle, `L`'s
unit diagonal implied. Halves the memory traffic versus storing them apart.

## Decision: no third-party test framework

`tests/TestFramework.h` is about 100 lines: a Meyers-singleton registry, a
`Registrar` type whose constructor registers a test before `main` runs, and four
macros.

**Why:** zero dependencies (goal 3), and the implementation is itself a lesson
in static initialisation order and macro hygiene.

**When to replace it:** the moment you want fixtures, parameterised tests,
death tests, or `--gtest_filter`. The `CHECK*` macros keep their names, so the
swap touches this one header and the `tests/CMakeLists.txt`, not the 61 test
cases.

## Decision: the parser is two passes

`readLogicalLines` strips comments, joins `+` continuations, and drops blanks.
The element loop then sees clean, self-contained lines with no lookahead.

Cheap, and it keeps the two concerns apart. The alternative — handling
continuations inside the element loop — means every element parser has to know
about them.

## Decision: unknown directives are a hard error

`.tran 1n 10n` fails loudly rather than being skipped. Silently ignoring a
directive means the user gets a DC answer when they asked for a transient one,
which is worse than a clear refusal. The message names what *is* supported.

## Numerical notes

- Comparisons of computed doubles use a combined relative and absolute
  tolerance. The absolute term matters because relative tolerance is meaningless
  near zero, which is where ground-referenced node voltages sit.
- The pivot tolerance (`1e-14`) is a magnitude, not a condition number. A matrix
  can pass it and still be badly conditioned. A condition-number estimate would
  be a genuine improvement and is not implemented.
- Resistance zero is rejected rather than clamped to a large conductance. SPICE
  users write a 0 V voltage source for a short, which MNA represents exactly.

## Style

- Doxygen `///` comments on every public API; `//` inside function bodies for
  reasoning that the signature cannot carry.
- `override` on every override, `final` where extension is not intended,
  `noexcept` on accessors, `explicit` on single-argument constructors.
- Members are `trailing_`; free functions and methods are `lowerCamelCase`;
  types are `UpperCamelCase`; constants are `kNamed`.
- Warnings are errors, including `-Wconversion` and `-Wold-style-cast`. Those
  two catch real bugs in numerical code, and turning them on at the start is far
  cheaper than retrofitting them.

## Open questions for later layers

- Should nonlinear devices restamp into a fresh system each Newton iteration, or
  update only the entries that changed? The second is faster and much easier to
  get wrong. Start with the first, measure, then decide.
- Layer 4 runs independent simulations in parallel. `Circuit` is move-only by
  design; per-thread copies should come from an explicit `clone()` so that
  sharing is never accidental.
- Once storage is sparse, `Matrix` and `MnaSystem` should probably merge — the
  separation only pays for itself while the dense matrix is independently useful.
