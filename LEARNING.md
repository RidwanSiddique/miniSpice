# Learning C++ through MiniSPICE

You know Python. This document teaches you the C++ you need for a role like the
Siemens EDA one, using the code in this repository as the worked example. Every
concept below points at a real file you can open, change, and break.

**How to use it.** Read a part, open the file it names, then do the exercises at
the end of that part. The exercises are ordered so each one compiles against the
code as it stands. Do not read straight through — the material only sticks when
you have made the compiler shout at you.

---

## Contents

- [Part 0 — What C++ is actually doing](#part-0--what-c-is-actually-doing)
- [Part 1 — The build: headers, translation units, CMake](#part-1--the-build-headers-translation-units-cmake)
- [Part 2 — Values, references, pointers, const](#part-2--values-references-pointers-const)
- [Part 3 — Classes](#part-3--classes)
- [Part 4 — RAII, ownership, and move semantics](#part-4--raii-ownership-and-move-semantics)
- [Part 5 — Polymorphism](#part-5--polymorphism)
- [Part 6 — The standard library](#part-6--the-standard-library)
- [Part 7 — Errors and exceptions](#part-7--errors-and-exceptions)
- [Part 8 — Templates, lambdas, and a little metaprogramming](#part-8--templates-lambdas-and-a-little-metaprogramming)
- [Part 9 — Floating point](#part-9--floating-point)
- [Part 10 — Tooling: debug, sanitize, profile](#part-10--tooling-debug-sanitize-profile)
- [Part 11 — A preview of threads](#part-11--a-preview-of-threads)
- [A six-week plan](#a-six-week-plan)
- [Interview questions this codebase prepares you for](#interview-questions-this-codebase-prepares-you-for)

---

## Part 0 — What C++ is actually doing

Four differences from Python drive nearly everything else.

**1. It compiles to machine code ahead of time.** There is no interpreter at
runtime. `minispice` is a file of instructions your CPU executes directly. Every
mistake the compiler can catch, it catches before the program ever runs — which
is why C++ error messages are long and why a clean build means much more than it
does in Python.

**2. Types are static and checked.** `double x` can only ever hold a double.
The compiler knows the size and layout of every object, which is what lets it
lay a `std::vector<double>` out as a flat block of 8-byte values with no
per-element boxing. `Matrix` holding a million doubles occupies 8 MB. A Python
list of a million floats occupies roughly 8× that and scatters them across the
heap. That difference is why EDA tools are written in C++.

**3. You control memory and lifetime.** Python frees objects when the last
reference disappears. C++ objects live in one of three places:

| Where | Lifetime | Example in this repo |
| --- | --- | --- |
| Stack | Until the enclosing `{ }` ends | `MnaSystem system` inside `solveOperatingPoint` |
| Heap | Until something frees it | The `Resistor` objects, owned by `unique_ptr` |
| Static | Whole program | `registry()` in `TestFramework.h` |

Getting heap lifetime wrong gives you leaks, double frees, and use-after-free.
The modern answer is Part 4, and it is the single most important part of this
document.

**4. There is no runtime safety net.** Reading past the end of a vector does not
raise `IndexError`; it reads whatever bytes happen to be there, and the program
continues with wrong data until it crashes somewhere unrelated. This is
*undefined behaviour*. Part 10's sanitizers are how you find it.

### Your first hour

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build -j
ctest --test-dir build --output-on-failure
./build/src/minispice examples/divider.sp --matrix
```

Now break it deliberately. In `src/devices/Resistor.cpp`, change
`addConductance(nodePlus(), nodeMinus(), conductance())` to use `resistance()`
instead. Rebuild, rerun the tests. Read which tests fail and what they print.
Put it back.

That loop — change, build, test, read the failure — is the job.

---

## Part 1 — The build: headers, translation units, CMake

**Read:** `include/minispice/Matrix.h` and `src/Matrix.cpp` side by side, then
`CMakeLists.txt`.

Python has one file with one meaning. C++ splits every component in two:

- A **header** (`.h`) *declares* what exists: names, types, signatures. It is the
  contract.
- A **source file** (`.cpp`) *defines* how it works.

Building happens in three stages.

**Preprocessor.** `#include "minispice/Matrix.h"` literally pastes the header's
text in. If a header gets pasted twice into the same file you get duplicate
definitions, which is what `#pragma once` at the top of every header prevents.

**Compiler.** Each `.cpp` plus everything it included becomes one *translation
unit*, compiled independently into an object file. This is why a header must
declare everything the source uses, and why changing a widely-included header
rebuilds half the project.

**Linker.** Object files are stitched together; every call site is matched to
exactly one definition. Two classic errors live here:

- `undefined reference to minispice::Matrix::setZero()` — you declared it in the
  header and forgot to define it in the `.cpp`, or forgot to list the `.cpp` in
  `src/CMakeLists.txt`.
- `multiple definition of ...` — you put a non-`inline` function body in a header
  that more than one `.cpp` includes.

That second one explains two things you will see in this repo. `toLowerCopy` in
`StringUtil.h` is marked `inline` because its body is in a header. And
`kGroundNode` in `Types.h` is `inline constexpr` so every translation unit shares
one object rather than each defining its own.

**The One Definition Rule:** every entity may be *declared* many times but
*defined* exactly once across the whole program. Nearly every linker error is
this rule being enforced.

### CMake

CMake generates the actual build files. The vocabulary in `CMakeLists.txt`:

```cmake
add_library(minispice_core STATIC Matrix.cpp ...)   # a bundle of object files
add_executable(minispice main.cpp)                  # something you can run
target_link_libraries(minispice PRIVATE minispice_core)
target_include_directories(minispice_core PUBLIC ../include)
```

`PUBLIC` / `PRIVATE` / `INTERFACE` describe *propagation*, and getting them right
is what keeps large builds sane:

- `PRIVATE` — needed to build this target, not by its users. Our warning flags.
- `PUBLIC` — needed by this target *and* by anything linking it. Our `include/`
  directory, because our headers appear in our public API.
- `INTERFACE` — not needed by us, only by our users. Header-only libraries.

Note why the simulator lives in a library rather than being compiled straight
into `minispice`: the tests link the exact same object files the CLI does. If
they compiled their own copies, a test could pass against code the shipped binary
never runs.

### Exercises

1. Delete `#pragma once` from `Matrix.h`, rebuild, and read the error. Restore it.
2. Declare `double trace() const;` in `Matrix.h` but do not define it, and call it
   from a test. Read the linker error. Now define it and make the test pass.
3. Add a new source file to `src/` but *not* to `src/CMakeLists.txt`, call
   something in it, and read the resulting error.
4. Run `cmake --build build --verbose` and find the actual `g++` command line for
   `Matrix.cpp`. Identify `-std=c++17`, the include path, and the warning flags.

---

## Part 2 — Values, references, pointers, const

**Read:** `include/minispice/Matrix.h`, `src/Circuit.cpp`.

In Python every name is a reference to an object. C++ makes you choose.

```cpp
Matrix a = b;          // copy: a is a new, independent matrix
Matrix& r = b;         // reference: another name for b. No copy. Cannot rebind.
const Matrix& cr = b;  // read-only reference. No copy, and cannot modify b.
Matrix* p = &b;        // pointer: an address. Can be null, can be reseated.
```

**The rule for parameters,** which this codebase follows throughout:

| Situation | Write |
| --- | --- |
| Read a big object | `const T&` — `stampInto(MnaSystem&)` takes its input this way |
| Modify the caller's object | `T&` — `stamp(MnaSystem& system)` |
| Cheap scalar (`int`, `double`) | by value |
| Take ownership | `std::unique_ptr<T>` by value — `Circuit::addDevice` |
| Might be absent | `const T*` and check for null |

Passing a `std::vector` or `std::string` by value copies every element. In a
solver's inner loop that is the difference between fast and unusable.

### const

`const` is a compile-time promise, and you should reach for it by default.

```cpp
double operator()(std::size_t r, std::size_t c) const;   // does not modify *this
const std::vector<double>& rhs() const noexcept;         // caller cannot modify
void addConductance(NodeIndex a, NodeIndex b, double g); // may modify *this
```

The trailing `const` on a member function is what lets a caller holding a
`const Matrix&` call it at all. Look at `Device::stamp(...) const` — that `const`
is load-bearing: it is the guarantee that makes it safe for several threads in
Layer 4 to stamp the same device list into their own private matrices at the
same time. `const` is not decoration; it is a threading precondition.

### Exercises

1. In `Circuit::stampInto`, change `const std::unique_ptr<Device>& device` to
   `std::unique_ptr<Device> device` (by value). Read the error and explain in one
   sentence why copying a `unique_ptr` is forbidden.
2. Remove the trailing `const` from `Matrix::rows()`. Find every call site that
   now fails and explain why.
3. Write a free function `double totalConductance(const Circuit&)` that sums the
   conductance of every resistor. You will need `dynamic_cast` — see Part 5.

---

## Part 3 — Classes

**Read:** `include/minispice/Matrix.h`, `include/minispice/NodeMap.h`.

```cpp
class Matrix {
public:                       // the interface
  Matrix(std::size_t rows, std::size_t cols);
  double& operator()(std::size_t r, std::size_t c);
private:                      // the implementation, invisible outside
  std::size_t rows_;
  std::vector<double> storage_;
};
```

Members are private by default and data members should stay that way. `NodeMap`
keeps a vector and a hash map in sync; making them public would let a caller
update one and not the other, and the class could never guarantee anything again.
That guarantee is the *class invariant*, and it is the whole reason classes exist.

### Constructors and the initializer list

```cpp
Matrix::Matrix(std::size_t rows, std::size_t cols)
    : rows_(rows), cols_(cols), storage_(rows * cols, 0.0) {}
```

Everything after the `:` is the *member initializer list*. Members are
constructed directly with those values. The alternative:

```cpp
Matrix::Matrix(std::size_t rows, std::size_t cols) {
  storage_ = std::vector<double>(rows * cols, 0.0);   // slower and worse
}
```

builds an empty vector first, then constructs a second one, then move-assigns.
Use the initializer list. List members in declaration order — the compiler
initialises them in that order no matter what you write, and `-Wall` warns when
the two disagree.

Two more things visible in the headers:

- **`explicit`** on `Matrix(std::size_t n)` blocks implicit conversion. Without
  it, a function taking a `Matrix` could be called with a bare `5` and silently
  get a 5×5 matrix. Mark single-argument constructors `explicit` unless you
  specifically want the conversion.
- **Delegating constructors.** `Matrix(n) : Matrix(n, n) {}` forwards to the
  other constructor instead of duplicating its body.

### Operator overloading

```cpp
double& Matrix::operator()(std::size_t r, std::size_t c) {
  return storage_[r * cols_ + c];
}
```

lets you write `m(1, 2) = 3.0`. Two overloads exist: the non-const one returns
`double&` so you can assign through it; the const one returns `double` by value.
The compiler picks based on whether the object is const.

Note the two levels of access: `operator()` is unchecked because it sits in the
solver's hot loop; `at()` bounds-checks and throws. The standard library makes
exactly the same split with `vector::operator[]` versus `vector::at`.

### Exercises

1. Add `Matrix operator+(const Matrix&) const` and test it. What should it do on
   a dimension mismatch, and why is that better than the alternative?
2. Add `Matrix transpose() const` with a test asserting `transpose().transpose()`
   equals the original.
3. Make `Matrix::storage_` public, then write code in a test that corrupts the
   matrix by resizing it directly. Revert. Write one sentence on what invariant
   you broke.

---

## Part 4 — RAII, ownership, and move semantics

This is the part that separates people who write C++ from people who write C with
classes. **Read:** `include/minispice/Circuit.h`, `src/Circuit.cpp`,
`src/Parser.cpp` (the last function).

### RAII

*Resource Acquisition Is Initialization*: a resource is owned by an object, the
constructor acquires it, the destructor releases it. Because C++ guarantees
destructors run when scope ends — including when an exception unwinds — the
release cannot be forgotten.

```cpp
Circuit parseNetlistFile(const std::string& path) {
  std::ifstream file(path);          // constructor opens
  if (!file) { throw std::runtime_error("cannot open " + path); }
  return parseNetlist(file, path);   // may throw from deep inside
}                                    // destructor closes, on every path
```

There is no `close()`. There is no `finally`. There is no path — normal return,
early return, or exception — on which the file stays open. Compare that to
`FILE* f = fopen(...)` where every return statement is a chance to leak.

### unique_ptr

```cpp
std::vector<std::unique_ptr<Device>> devices_;
```

`unique_ptr<T>` owns a heap object and deletes it in its destructor. So:

- No `delete` appears anywhere in this codebase.
- A leak is not possible; when the `Circuit` dies, every device dies.
- Ownership is visible in the type. A function taking `unique_ptr<Device>` by
  value is announcing that it takes ownership.

Why pointers at all? Because `std::vector<Device>` cannot work: the vector needs
each element to be the same size, and a `Resistor` and a `VoltageSource` are not.
Storing them by value would *slice* each one down to its `Device` base part,
destroying exactly the data the derived class added. Polymorphism requires a
pointer or a reference. See Part 5.

### Move semantics

`unique_ptr` cannot be copied — two owners would both delete. It can be *moved*:
ownership transfers and the source is left empty.

```cpp
void Circuit::addDevice(std::unique_ptr<Device> device) {
  devices_.push_back(std::move(device));
}
// call site:
circuit.addDevice(std::make_unique<Resistor>("r1", np, nm, 1000.0));
```

`std::move` does not move anything. It is a cast that says "treat this as
something I am finished with, so you may steal its guts". The stealing is done
by the move constructor.

This matters for performance far beyond smart pointers. When
`Matrix::multiply` returns a `std::vector<double>` by value, no copy occurs: the
vector's move constructor takes the heap buffer and leaves the local empty.
Returning a large container by value is the right thing to do in modern C++, and
"optimising" it into an out-parameter usually makes it slower.

### The rule of zero, three, five

Five special member functions can be generated for you: destructor, copy
constructor, copy assignment, move constructor, move assignment.

- **Rule of zero:** if your class holds only members that manage themselves
  (`vector`, `string`, `unique_ptr`), declare none of them. `Matrix` does exactly
  this and is fully correct.
- **Rule of five:** if you must write one — because you manage a raw resource —
  you almost certainly need all five.

`Circuit` declares all five deliberately: copy `= delete`, move `= default`. It
holds `unique_ptr`s, so copying was already impossible; spelling it out says
*intentionally move-only* rather than leaving the reader to work it out.

### Exercises

1. In `Circuit::addDevice`, remove the `std::move`. Read the error. That message
   is what "this type is move-only" looks like.
2. Write `Circuit clone() const` that deep-copies the device list. You will need
   a `virtual std::unique_ptr<Device> clone() const` on `Device`, implemented in
   each device. Layer 4 needs this; write it now. Test that mutating the clone
   leaves the original alone.
3. Add a class with a `std::cout` line in its constructor and destructor. Create
   one on the stack, one in a `unique_ptr`, and one in a `vector`, and predict
   the order of the messages before you run it.
4. Deliberately leak: `new Resistor(...)` with no `delete`, in a test. Build with
   `-DMINISPICE_ENABLE_ASAN=ON` and read the LeakSanitizer report.

---

## Part 5 — Polymorphism

**Read:** `include/minispice/Device.h`, then any two files in
`include/minispice/devices/`, then `Circuit::stampInto`.

```cpp
class Device {
public:
  virtual ~Device() = default;
  virtual void stamp(MnaSystem& system) const = 0;
  virtual std::string typeName() const = 0;
};

class Resistor final : public TwoTerminalDevice {
  void stamp(MnaSystem& system) const override;
};
```

- **`virtual`** means the call is resolved at runtime from the object's actual
  type, via a hidden pointer to a *vtable* — a per-class table of function
  addresses. That indirection is the cost of polymorphism: one extra load, and
  usually no inlining.
- **`= 0`** makes it *pure virtual*. `Device` cannot be instantiated and every
  concrete subclass must implement it.
- **`override`** is not style. If the base signature changes, `override` turns a
  silent "you accidentally declared a brand new function nobody calls" bug into a
  compile error. Put it on every override.
- **`final`** says no further derivation. It documents intent and lets the
  compiler devirtualise when it can prove the static type.

### The virtual destructor

```cpp
virtual ~Device() = default;
```

Without `virtual`, `delete` through a `Device*` that actually points at a
`Resistor` runs only `~Device`. Whatever the derived class owned leaks, and the
standard calls the whole thing undefined behaviour. **A base class with any
virtual function needs a virtual destructor.** You will be asked this in an
interview. `-Wnon-virtual-dtor`, enabled in this build, catches it.

### Slicing

```cpp
Device d = someResistor;   // copies only the Device part; the rest is gone
```

This is why `Device`'s copy constructor is `protected` here rather than public.
It is also why the device list holds pointers.

### The payoff

```cpp
void Circuit::stampInto(MnaSystem& system) const {
  for (const std::unique_ptr<Device>& device : devices_) {
    device->stamp(system);
  }
}
```

Three lines, and they never change. Not when Layer 2 adds a diode, not when it
adds a MOSFET. Compare the alternative — a `switch` on a device-type enum — which
would have to be edited, and re-tested, for every new device, in every place it
appeared. That difference is the *open/closed principle*, and this loop is the
concrete reason it is worth caring about.

### dynamic_cast

`solveOperatingPoint` needs the branch index, which only `VoltageSource` has:

```cpp
const auto* source = dynamic_cast<const VoltageSource*>(device.get());
if (source == nullptr) { continue; }
```

`dynamic_cast` on a pointer returns null when the object is not that type. It is
the honest way to ask, but reaching for it often means the interface is missing
something. A cleaner design would put `virtual void reportResults(...)` on
`Device`. Worth doing when Layer 2 adds inductors, which will need the same
treatment — note it, then fix it once there are two cases rather than one.

### Exercises

1. Delete `virtual` from `~Device`. Build (`-Wnon-virtual-dtor` will stop you),
   then temporarily disable that warning, add a `std::vector<double>` member to
   `Resistor`, and watch LeakSanitizer report the leak.
2. Remove `override` from `Resistor::stamp` and change its signature to
   `stamp(MnaSystem& system)` — no `const`. It still compiles. Now find out why
   the resistor stops contributing to the matrix. This is the bug `override`
   exists to prevent.
3. Add an `Inductor`. At DC it is a short circuit, which means a branch unknown
   with a constraint row `v(n+) − v(n−) = 0` — structurally a 0 V voltage source.
   It needs `extraUnknownCount() == 1` and an `assignBranch` override. Write the
   stamp test and a circuit test first.
4. Replace the `dynamic_cast` in `DcAnalysis.cpp` with a virtual function on
   `Device`. Which version would you defend in code review, and why?

---

## Part 6 — The standard library

**Read:** `include/minispice/NodeMap.h`, `src/Parser.cpp`.

### Containers you will actually use

| Container | Use it for | Cost |
| --- | --- | --- |
| `std::vector<T>` | Almost everything | O(1) index, contiguous, cache-friendly |
| `std::unordered_map<K,V>` | Name lookup — `NodeMap::indices_` | O(1) average, scattered in memory |
| `std::map<K,V>` | When you need sorted order | O(log n), a red-black tree |
| `std::string` | Text | Small strings usually avoid heap allocation |
| `std::array<T,N>` | Fixed compile-time size | On the stack, zero overhead |

**Default to `vector`.** Even for lookups over a few dozen items, a linear scan
of a contiguous vector often beats a hash map, because the vector fits in cache
and the map chases pointers. Measure before assuming otherwise.

`NodeMap` keeps both: a vector for index→name and stable ordering, a hash map for
name→index during parsing. Two representations of the same data, each for a
different access pattern. That is a normal and correct thing to do.

### Iterators and the find idiom

```cpp
const auto it = indices_.find(key);
if (it != indices_.end()) {
  return it->second;
}
```

`end()` is one past the last element and means "not found". Note this is *one*
lookup. Writing `if (m.count(k)) return m[k];` hashes the string twice — and
`operator[]` on a map *inserts* a default value when the key is missing, which is
a real bug in a read path.

### Range-for and structured bindings

```cpp
for (const std::unique_ptr<Device>& device : devices_) { ... }

for (const auto& [name, volts] : solution.nodeVoltages()) { ... }   // C++17
```

Take the `&`. Without it you copy every element.

### auto

Use `auto` when the type is obvious from the right-hand side or unspeakably long
(iterators, lambdas). Spell the type out when it carries information the reader
needs. `const auto* source = dynamic_cast<const VoltageSource*>(...)` is fine
because the cast names the type; `const std::unique_ptr<Device>& device` is
spelled out because "this is a non-owning reference to an owned device" is
exactly what the reader needs to know.

### Algorithms

```cpp
std::transform(s.begin(), s.end(), s.begin(), [](unsigned char ch) {
  return static_cast<char>(std::tolower(ch));
});
std::iota(perm_.begin(), perm_.end(), std::size_t{0});   // fill 0,1,2,...
std::swap(lu_(pivotRow, c), lu_(k, c));
```

`<algorithm>` and `<numeric>` are worth an hour of browsing. `sort`, `find_if`,
`accumulate`, `min_element`, `all_of`, `count_if` cover most of what you would
write a loop for.

### Exercises

1. Rewrite `Matrix::maxAbsDiff` using `std::inner_product` or `std::transform`.
   Is it clearer? Benchmark both at n = 1000.
2. Change `NodeMap::indices_` from `unordered_map` to `map` and rerun the tests.
   Anything break? Why not? What changed about the guarantees?
3. Use `std::sort` and a lambda to print node voltages in descending order.
4. In `readLogicalLines`, replace the manual `find_first_not_of` with something
   from `<algorithm>`. Keep the tests green.

---

## Part 7 — Errors and exceptions

**Read:** `include/minispice/LinearSolver.h`, `include/minispice/Parser.h`,
`src/main.cpp`.

```cpp
class SingularMatrixError : public std::runtime_error { ... };
class ParseError : public std::runtime_error { ... };
```

Both derive from `std::runtime_error` so that a caller who only cares that
something failed can `catch (const std::exception&)`, while one that wants to
react specifically can catch the precise type. Exception types should form a
hierarchy for exactly that reason.

**Catch by const reference.** `catch (std::exception e)` slices the object down
to the base type and loses the real message — the same slicing problem as Part 5.

**Throw by value, catch by reference.** Always.

### Why exceptions and not error codes

Look at the call chain: `main` → `parseNetlistFile` → `parseNetlist` →
`parseSpiceValue`. With error codes, every one of those functions would need a
return-code parameter and a check at every call site, and the actual logic would
be buried. With exceptions, the error travels straight from where it is detected
to the one place equipped to report it, and RAII guarantees everything in between
is cleaned up on the way.

`main.cpp` has exactly one `try` block, at the top. That is the shape to aim for:
throw where the problem is detected, catch where it can be reported.

### Exception safety

Because destructors run during unwinding, RAII types clean up automatically.
Which gives the practical rule: **never own a raw resource directly.** Put it in
a `unique_ptr`, a container, or a small RAII wrapper, and exception safety mostly
takes care of itself.

### noexcept

`noexcept` promises a function will not throw. It matters for accessors (the
compiler optimises harder) and it matters a lot for move constructors —
`std::vector` will only use your move constructor when reallocating if it is
`noexcept`, otherwise it copies to preserve its strong guarantee. If a function
marked `noexcept` throws anyway, the program calls `std::terminate` immediately.

### Error messages are part of the interface

```
line 4: unknown element type 'x' in 'X9'; Layer 1 supports R, C, V and I
```

Compare with `parse error`. The posting asks for "excellent written
communication ... demonstrated through software documentation". The strings your
program prints are part of that. `ParseError` carries a line number because a
parse error without one is useless to whoever wrote the file.

### Exercises

1. Feed `minispice` a netlist with a bad value, a bad element, a bad directive,
   and a missing file. Are all four messages good enough to act on without
   opening the source?
2. Add a `.tran` directive that throws a `ParseError` naming the layer that will
   implement it. Test it.
3. Make `SingularMatrixError` carry the offending row index as a member, and use
   it in `main.cpp` to print the *node name* that has no DC path to ground. This
   is a genuine usability improvement and a good small PR to point at.

---

## Part 8 — Templates, lambdas, and a little metaprogramming

This codebase deliberately uses few templates. You still need to read them.

```cpp
template <typename T>
T maxOf(const T& a, const T& b) { return (a > b) ? a : b; }
```

A template is a recipe. The compiler generates a separate function for each type
you use it with, at compile time — which is why template code lives in headers,
and why template error messages are enormous.

You already use templates constantly: `std::vector<double>` and
`std::unique_ptr<Device>` are instantiations.

### Lambdas

```cpp
std::transform(s.begin(), s.end(), s.begin(),
               [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
```

An anonymous function object. The `[]` is the *capture list*:

```cpp
[]        captures nothing
[x]       captures x by copy
[&x]      captures x by reference
[=]       captures everything used, by copy
[&]       captures everything used, by reference
```

Be careful with `[&]` on a lambda that outlives the scope it was created in — the
references dangle. That will matter in Layer 4, where lambdas are queued onto a
thread pool and run later.

### Exercises

1. Make `Matrix` a template on the scalar type: `Matrix<double>`, `Matrix<float>`.
   Run the solver tests in `float` and observe the accuracy loss. This is a real
   EDA trade-off — half the memory, half the precision.
2. Write `template <typename Predicate> std::vector<const Device*> findDevices(
   const Circuit&, Predicate)` and use it with a lambda to collect all resistors
   above 1 kΩ.

---

## Part 9 — Floating point

A simulator is a machine for accumulating rounding error. Know these.

**`0.1 + 0.2 != 0.3`.** Binary floating point cannot represent 0.1 exactly. Never
compare computed doubles with `==`. Use `CHECK_NEAR` or `nearlyEqual`, which take
both a relative and an absolute tolerance — relative alone is meaningless near
zero, which is precisely where a ground-referenced node voltage sits.

**`double` has about 15–16 significant decimal digits.** `float` has about 7. The
solver is `double` throughout; that is not negotiable for circuit matrices.

**Catastrophic cancellation.** Subtracting two nearly equal numbers destroys
precision: the leading digits cancel and you are left with amplified noise. This
is why partial pivoting matters. Dividing by a tiny pivot scales that noise up
and can turn a well-posed circuit into nonsense.

**Condition number.** A measure of how much a matrix amplifies input error. The
pivot tolerance in `LuDecomposition` is a magnitude check, not a conditioning
check — a matrix can pass it and still be badly conditioned. A circuit mixing
1 mΩ and 1 TΩ produces exactly that, and it is a real limitation of the current
code, documented in the README.

**Check the residual.** For any linear solve, compute `A·x − b` and confirm it is
at rounding-error level. `Dc.KirchhoffCurrentLawHoldsAtEveryNode` does this, and
it is the single most valuable test in the suite.

### Exercises

1. Add a test with a 1 mΩ and a 1 GΩ resistor in the same circuit. How large does
   the residual get? Document the finding in the README's limitations section.
2. Disable pivoting (always pick `pivotRow = k`) and rerun the solver tests.
   Which fail, and does the answer become wrong or does it blow up outright?
3. Write a test that fails only when comparing with `==` but passes with
   `CHECK_NEAR`. Keep it as documentation.

---

## Part 10 — Tooling: debug, sanitize, profile

The posting lists "debugging, profiling" explicitly. Being able to talk about
these tools concretely is worth more than another feature.

### gdb

```bash
cmake -S . -B build-debug -DCMAKE_BUILD_TYPE=Debug && cmake --build build-debug -j
gdb --args ./build-debug/src/minispice examples/ladder.sp
```

```
break minispice::LuDecomposition::LuDecomposition   set a breakpoint
run                                                 start
bt                                                  backtrace
print lu_(0,0)                                      evaluate an expression
next / step / finish                                over / into / out
watch pivotMag                                      break when a value changes
```

Learn `bt`, `print`, `next`, `step`. That is 90% of real debugging.

### Sanitizers

Compiler instrumentation that catches undefined behaviour at runtime. Nearly
free to enable and they find bugs tests never will.

```bash
cmake -S . -B build-asan -DCMAKE_BUILD_TYPE=Debug -DMINISPICE_ENABLE_ASAN=ON
cmake --build build-asan -j && ctest --test-dir build-asan --output-on-failure
```

- **ASan** — buffer overflows, use-after-free, leaks.
- **UBSan** — signed overflow, bad casts, misaligned access.
- **TSan** — data races. Not useful yet; essential in Layer 4. It is mutually
  exclusive with ASan, so it gets its own build directory.

CI runs the sanitized build on every push. Saying so in an interview is worth
more than saying your tests pass.

### valgrind

```bash
valgrind --leak-check=full ./build-debug/tests/test_dc_analysis
```

Slower than ASan and needs no rebuild. Useful on a binary you cannot recompile.

### perf

For Layer 3, but try it now to get a baseline:

```bash
perf stat ./build/src/minispice examples/ladder.sp
perf record -g ./build/src/minispice big_circuit.sp
perf report          # sorted by time; expect LuDecomposition's inner loop on top
```

The Layer 3 deliverable is a README table of before/after numbers you measured
yourself. Take the "before" measurements *now*, while the dense solver is the
only thing there — you cannot go back for them later.

### clang-format and clang-tidy

```bash
clang-format -i src/*.cpp include/minispice/*.h
clang-tidy -p build src/Parser.cpp
```

`CMAKE_EXPORT_COMPILE_COMMANDS` is already on, so clang-tidy and clangd work with
no extra setup. Add a `.clang-format` file and a format check to CI — it is a
five-minute change that makes the repo look maintained.

### Exercises

1. Set a breakpoint in `Resistor::stamp`, run the divider example, and print
   `conductance()` and both node indices at each hit.
2. Introduce an off-by-one in `LuDecomposition` (`r <= n` instead of `r < n`).
   Find it with ASan. Read the report carefully — it names the file and line.
3. Generate a 2000-node ladder netlist with a Python script, time it with
   `perf stat`, and record the result. That is your Layer 3 baseline.
4. Add a `format-check` job to `.github/workflows/ci.yml`.

---

## Part 11 — A preview of threads

Layer 4 is where this becomes real. The concepts, briefly, so you can read them
in the code you will write:

- **Data race:** two threads access the same memory, at least one writes, with no
  synchronisation. Undefined behaviour, and it usually shows up as a wrong answer
  rather than a crash.
- **`std::mutex` + `std::lock_guard`:** RAII for locks. The guard's destructor
  unlocks, including on the exception path. Never call `lock()`/`unlock()` by
  hand.
- **`std::atomic<T>`:** lock-free operations on a single value. Right for a
  counter, wrong for anything with an invariant across two variables.
- **`std::thread` / `std::async` / a thread pool:** for Monte Carlo you want a
  pool. Creating 100,000 threads for 100,000 samples does not work; a pool of
  N workers pulling from a queue does.
- **`const` and immutability:** the easiest concurrency is no sharing. This is
  why `Device::stamp` is `const` — many threads can stamp the same device list
  into their own private `MnaSystem` with no locking at all. That design decision
  was made in Layer 1 specifically to make Layer 4 easy.
- **ThreadSanitizer:** run it, and say you ran it.

---

## A six-week plan

Assumes you already have Layer 1 in front of you. Adjust the pace, keep the order.

**Week 1 — Read and break.** Parts 0–3. Read every file in this repo top to
bottom. Do the Part 1–3 exercises. Deliberately break things and read the errors.
By Friday you should be able to explain `--matrix` output line by line.

**Week 2 — Ownership.** Parts 4–5. Implement `Device::clone()` and
`Circuit::clone()`. Add the `Inductor`. Commit each as a separate, well-described
commit.

**Week 3 — Library and errors.** Parts 6–7. Improve the error messages until a
stranger could fix their netlist without reading the source. Add `.print` support.
Get test coverage to the point where deleting any line of a stamp breaks a test.

**Week 4 — Numerics and tooling.** Parts 9–10. Take profiling baselines. Learn
gdb properly. Add clang-format and a CI format check. Write the
ill-conditioning test and document the finding.

**Week 5–6 — Layer 2.** Diode with Newton–Raphson, then the level-1 MOSFET.
This is where the real engineering starts: convergence criteria, damping,
`gmin` stepping. Produce the ngspice comparison plot. Per the plan you are
following, that plot is the single most persuasive artifact in the whole project
— get to it as early as you can.

**Throughout.** One commit per logical change, imperative mood, body explaining
*why*. Your commit history is being read.

---

## Interview questions this codebase prepares you for

Answer each one out loud, then check yourself against the file named.

1. *Why does a base class need a virtual destructor?* — `Device.h`
2. *What is object slicing and how do you avoid it?* — `Device.h`, `Circuit.h`
3. *`unique_ptr` vs `shared_ptr` — when would you use each?* — `Circuit.h`. Here:
   single owner, no cycles, no reference counting, so `unique_ptr`.
4. *What does `std::move` actually do?* — `Circuit.cpp`. A cast, not a move.
5. *Explain RAII with a real example.* — `parseNetlistFile` in `Parser.cpp`
6. *Rule of zero / three / five?* — `Matrix` (zero) and `Circuit` (five).
7. *Why is `const` on a member function significant for threading?* —
   `Device::stamp`, and Layer 4's design.
8. *When would you pick a `vector` over an `unordered_map`?* — `NodeMap.h`
9. *Why never compare floats with `==`?* — `TestFramework.h`, Part 9
10. *Why is partial pivoting mandatory here rather than optional?* —
    `LinearSolver.cpp` and the structural zero in `VoltageSource.h`
11. *How would you make this simulator handle 100,000 nodes?* — Layer 3. Dense is
    `O(n²)` memory and `O(n³)` time; circuit matrices are ~99.9% sparse.
12. *How do you find a memory bug?* — Part 10, and point at the CI config.
13. *How would you extend this to support a new device?* — one class, one parser
    case, zero edits to existing devices. Explain *why* that is true.

The last one is the question this whole project exists to answer.
