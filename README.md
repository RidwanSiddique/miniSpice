# MiniSPICE

A circuit simulator written from scratch in C++17 — no numerical libraries, no
test framework dependency, no solver you did not write yourself.

**Layer 1 (current):** SPICE netlist parser, Modified Nodal Analysis assembly,
dense LU solve with partial pivoting, DC operating-point analysis.

```console
$ minispice examples/ladder.sp

Circuit: Four-resistor ladder
  devices: 5, nodes: 3, branch unknowns: 1, system size: 4

DC operating point
------------------
  v(1) = 12.000000 V
  v(2) = 7.304348 V
  v(3) = 4.173913 V

  i(v1) = -4.695652 mA

  (positive current flows into the n+ terminal, so a source delivering
   power reads negative)
```

Those numbers are exact: v(2) = 168/23 V and v(3) = 96/23 V, worked out by hand
in `tests/test_dc_analysis.cpp` before the code was written.

---

## Contents

- [Build](#build)
- [Usage](#usage)
- [Netlist syntax](#netlist-syntax)
- [How it works](#how-it-works)
- [Architecture](#architecture)
- [Testing](#testing)
- [Benchmarks](#benchmarks)
- [Known limitations](#known-limitations)
- [Roadmap](#roadmap)

---

## Build

Requires a C++17 compiler and CMake 3.16 or newer. Nothing else.

```bash
git clone <this repo> && cd minispice
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
```

The binary lands at `build/src/minispice`.

### Build options

| Option | Default | Effect |
| --- | --- | --- |
| `MINISPICE_BUILD_TESTS` | `ON` | Build and register the unit tests |
| `MINISPICE_ENABLE_WERROR` | `ON` | Treat warnings as errors |
| `MINISPICE_ENABLE_ASAN` | `OFF` | Build with AddressSanitizer and UBSan |

A sanitized build, which is what CI runs on every push:

```bash
cmake -S . -B build-asan -DCMAKE_BUILD_TYPE=Debug -DMINISPICE_ENABLE_ASAN=ON
cmake --build build-asan -j
ctest --test-dir build-asan --output-on-failure
```

---

## Usage

```
minispice <netlist.sp> [options]

  --matrix     print the assembled MNA system before solving
  --help       show usage
```

`--matrix` prints the system in `[ A | b ]` form, which is the fastest way to
check a stamp against a hand-derived matrix:

```console
$ minispice examples/divider.sp --matrix

MNA system [ A | b ]:
  [     0.001000    -0.001000     1.000000 |      0.000000 ]
  [    -0.001000     0.002000     0.000000 |      0.000000 ]
  [     1.000000     0.000000     0.000000 |     10.000000 ]
```

Row 0 is KCL at `in`, row 1 is KCL at `mid`, row 2 is the constraint
`v(in) − v(0) = 10`. The zero in the bottom-right corner is why the solver
pivots.

---

## Netlist syntax

```spice
Title line — the first line is always the title
* whole-line comment
R1 in  out 10k          ; resistor, with an inline comment
C1 out 0   1u           ; capacitor (open circuit at DC)
V1 in  0   DC 5         ; independent voltage source
I1 0   out 1m           ; independent current source
+ continuation of the previous line
.op                     ; DC operating point
.end
```

- Node names are arbitrary; `0`, `gnd` and `ground` are the reference node.
- Everything is case-insensitive.
- Engineering suffixes: `T G MEG K M MIL U N P F`. **`M` is milli, `MEG` is
  mega** — as in real SPICE. Trailing units are ignored, so `10kOhm` works.
- Current-source sign convention: positive current flows *into* `n+`, through
  the source, and out of `n−`. So `I1 0 a 1m` injects 1 mA into node `a`.

---

## How it works

Nodal analysis writes one KCL equation per node. That works for elements whose
current is a function of node voltage — resistors, current sources — and fails
for an ideal voltage source, whose current is whatever the rest of the circuit
demands.

*Modified* nodal analysis fixes this by promoting that unknown current to an
unknown of the system. For `N` non-ground nodes and `M` voltage sources:

```
x = [ v₁ … v_N | i₁ … i_M ]ᵀ           an (N+M) vector
A x = b                                 an (N+M) × (N+M) system
```

Rows `0…N−1` are KCL at each node. Rows `N…N+M−1` are the branch constraints
`v(n+) − v(n−) = V`.

Each device contributes by *stamping* — adding its own entries into `A` and `b`
and nothing else. A resistor of conductance `g` between nodes `a` and `b`
stamps the four-element pattern

```
A(a,a) += g    A(a,b) −= g
A(b,a) −= g    A(b,b) += g
```

which is just KCL written down: the current leaving `a` is `g(v_a − v_b)`. Every
linear two-terminal element is a variation on this. A voltage source stamps ±1
into its node rows and its own constraint row — see the derivation in
`include/minispice/devices/VoltageSource.h`.

Ground gets no row and no column. Its voltage is zero by definition, so its KCL
equation is redundant; including it would make the matrix singular.

The assembled system is factored as `PA = LU` with partial pivoting and solved
by forward/back substitution. **Pivoting is mandatory, not an optimisation:**
every voltage-source constraint row has a structural zero on the diagonal, so
the very first circuit you simulate divides by zero without it.

---

## Architecture

```
include/minispice/         public headers (Doxygen comments on every API)
  Types.h                  NodeIndex, BranchIndex, the kGroundNode sentinel
  Matrix.h                 dense row-major matrix
  LinearSolver.h           LU decomposition + solve, SingularMatrixError
  MnaSystem.h              the [A | b] system and the stamping primitives
  Device.h                 abstract Device, TwoTerminalDevice
  devices/                 Resistor, Capacitor, VoltageSource, CurrentSource
  NodeMap.h                node name <-> matrix index
  Circuit.h                owns the devices, assembles the system
  Parser.h                 netlist -> Circuit
  DcAnalysis.h             operating-point solve, labelled results
src/                       implementations + main.cpp (the CLI)
tests/                     unit tests and the ~100-line test framework
examples/                  netlists, each annotated with its hand-worked answer
docs/design-notes.md       why the design is shaped this way
```

The dependency direction is one-way:

```
Parser ──► Circuit ──► Device ──► MnaSystem ──► Matrix
                                        │
DcAnalysis ─────────────────────────────┴──► LinearSolver
```

No device knows how the matrix is stored, how it is solved, or what other
devices exist. Two consequences that the later layers depend on:

- **Adding a device** means writing one new class and one line in the parser's
  dispatch. Zero existing files change. That is what makes Layer 2's diode and
  MOSFET additive rather than invasive.
- **Replacing the storage** means changing `Matrix` and `MnaSystem` only. Layer
  3 swaps dense arrays for compressed sparse row without touching a device.

---

## Testing

65 test cases across 5 binaries, run by CTest:

```console
$ ctest --test-dir build --output-on-failure
    Start 1: test_matrix            Passed
    Start 2: test_solver            Passed
    Start 3: test_devices           Passed
    Start 4: test_parser            Passed
    Start 5: test_dc_analysis       Passed
100% tests passed out of 5
```

The tests are layered deliberately:

| Binary | What it pins down |
| --- | --- |
| `test_matrix` | Storage layout, bounds checking, matrix–vector product |
| `test_solver` | LU against a hand-factored 3×3, determinant, pivoting on a zero diagonal, singular detection, residual size, a 50×50 system |
| `test_devices` | Each stamp's matrix entries in isolation, so a wrong answer names the guilty device |
| `test_parser` | Suffix parsing (including `M` vs `MEG`), comments, continuations, ground aliases, and every error path with its line number |
| `test_dc_analysis` | Whole circuits against answers computed on paper, plus a residual check and a 200-node ladder |

Two habits worth calling out, because they are what the tests are really for:

1. **Expected values are hand-derived, not captured from the program.** A test
   written by pasting in the program's own output proves only that the program
   is deterministic. Writing `Solver.ReusesFactorisationForManyRightHandSides`
   caught an arithmetic error in the *test author's* working, which is exactly
   the failure mode this discipline exists for.
2. **Property-based checks alongside worked examples.** `Dc.KirchhoffCurrentLaw
   HoldsAtEveryNode` substitutes the solution back into the assembled system and
   requires the residual to sit at rounding-error level. It keeps catching bugs
   long after the hand-worked cases stop.

Floating-point comparisons go through `nearlyEqual` / `CHECK_NEAR` with both a
relative and an absolute tolerance. Never `==`.

The whole suite runs clean under AddressSanitizer and UndefinedBehaviorSanitizer.

---

## Benchmarks

Layer 3 replaces the dense solver with sparse storage and adds the before/after
table here — circuit size, dense time, sparse time, peak memory, speedup. The
dense factorisation is `O(n³)` in time and `O(n²)` in memory, so the numbers
should be dramatic on anything realistic.

Current baseline, for reference: a 201-node ladder (a 202×202 system) solves in
well under a millisecond, which is exactly the regime where dense is fine and
sparsity does not yet matter.

---

## Known limitations

- **DC only.** No transient, AC, or nonlinear analysis yet — those are Layer 2.
- **Four device types.** R, C, V, I. No inductors, diodes, or transistors.
- **Dense solver.** Memory grows as `O(n²)`, so a few thousand nodes is the
  practical ceiling. Real circuit matrices are 99.9% zeros; Layer 3 exploits it.
- **Capacitors parse but do not stamp.** Correct at DC (a capacitor is an open
  circuit), deliberately, so that the same netlists run unchanged under Layer 2.
- **No subcircuits, models, or parameter sweeps.** `.subckt`, `.model` and
  `.param` are not implemented; unknown directives are a hard parse error rather
  than a silent skip.
- **No inductors.** They need a branch unknown like a voltage source and are a
  natural first exercise.

---

## Roadmap

| Layer | Adds | Status |
| --- | --- | --- |
| 1 | Netlist parser, MNA, dense LU, DC operating point | **done** |
| 2 | Diode and level-1 MOSFET, Newton–Raphson, transient analysis with trapezoidal integration, validation against ngspice | next |
| 3 | Compressed sparse row storage, sparse LU with fill-reducing ordering, `perf` profiling with before/after numbers | |
| 4 | Thread pool for independent runs — corners, sweeps, Monte Carlo — with a scaling plot and a ThreadSanitizer run | |
| 5 | Statistical device variation, Monte Carlo yield estimation, and an ML surrogate that concentrates simulation effort near the failure boundary | |
| 6 | Qt waveform viewer: `QPainter` plotting with zoom, pan and cursors, a Model/View table of node voltages, simulation on a worker thread | |
| 7 | Natural-language front end that calls the simulator as a tool and verifies its own claims against the numeric output | |

---

## License

MIT.
