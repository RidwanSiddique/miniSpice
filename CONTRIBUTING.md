# Contributing to MiniSPICE

## Before you start

Read `docs/design-notes.md`. It explains why the code is shaped the way it is,
including the constraints imposed by layers that are not written yet. Most
review comments on this project trace back to something in that document.

## Building

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build -j
ctest --test-dir build --output-on-failure
```

Warnings are errors by default and that is not negotiable in a pull request.
`-Wconversion` in particular catches real bugs in numerical code.

Before opening a PR, run the sanitized build too:

```bash
cmake -S . -B build-asan -DCMAKE_BUILD_TYPE=Debug -DMINISPICE_ENABLE_ASAN=ON
cmake --build build-asan -j && ctest --test-dir build-asan --output-on-failure
```

## Adding a device

The whole point of the `Device` interface is that this is a contained change.

1. Add `include/minispice/devices/YourDevice.h` deriving from
   `TwoTerminalDevice` (or from `Device` directly if it has more terminals).
2. Implement `stamp`, `typeName`, and — if it needs a branch current —
   `extraUnknownCount` and `assignBranch`.
3. Document the stamp *derivation* in the header comment, not just its result.
   The next person needs to be able to check your signs.
4. Add the source file to `src/CMakeLists.txt` and one `case` to the parser's
   dispatch switch.
5. Add stamp tests to `tests/test_devices.cpp` that assert the individual matrix
   entries, and at least one whole-circuit test in `tests/test_dc_analysis.cpp`
   with a hand-computed expected value.

If step 5 is hard to write, the device probably needs a different interface —
say so in the PR rather than working around it.

## Tests

- Expected values are derived by hand and the derivation goes in a comment. Do
  not paste in what the program printed; that only proves it is deterministic.
- Never compare computed doubles with `==`. Use `CHECK_NEAR` with a stated
  tolerance, and say in a comment why that tolerance is the right one.
- Cover the failure paths. A parse error without a line number is a bug.
- Prefer a property that must hold (a residual, a conservation law) over one
  more worked example. Properties keep finding bugs after examples stop.

## Commit messages

Imperative mood, capitalised, no trailing period, under about 72 characters:

```
Add sparse CSR storage to Matrix
Fix sign convention for grounded current sources
Reject netlists with no DC path to ground
```

Not `fixed stuff`, not `wip`, not `updates`. The body — separated by a blank
line — explains *why*, since the diff already shows *what*. If a commit needs
the word "and", it is probably two commits.

## Code review

Reviews are about the code. Explain the reasoning behind a suggestion, not just
the preference. If a discussion runs past two rounds, move it to a call and post
the conclusion in the thread so it is on the record.

Reviewers: separate "this is wrong" from "I would have done it differently" and
say which one you mean.
