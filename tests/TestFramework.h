/// \file TestFramework.h
/// \brief A ~100-line test framework with no external dependencies.
///
/// Why hand-rolled rather than GoogleTest or Catch2? Two reasons, and both are
/// worth being able to defend:
///
///   1. The project has zero third-party dependencies, so `git clone && cmake`
///      works on any machine with a compiler, including an offline one.
///   2. Writing it teaches static initialisation order, function pointers and
///      macro hygiene, which are exactly the C++ mechanics a test framework is
///      built out of.
///
/// Swapping to GoogleTest later is a contained change: the CHECK macros keep
/// their names and only this header changes. See docs/design-notes.md.
#pragma once

#include <cmath>
#include <cstdlib>
#include <exception>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace minispice::testing {

/// One registered test case: a name and the function that runs it.
struct TestCase {
  std::string suite;
  std::string name;
  void (*function)();   ///< plain function pointer; no state, so no std::function
};

/// The global registry.
///
/// It is a function-local static rather than a namespace-scope global on
/// purpose. Namespace-scope objects in different translation units are
/// initialised in an unspecified order, so a test in one .cpp file could try to
/// register itself before the registry in another .cpp file exists - the "static
/// initialisation order fiasco". A function-local static is constructed on first
/// call, which cannot happen too early. This is the Meyers singleton, and it is
/// the standard fix.
inline std::vector<TestCase>& registry() {
  static std::vector<TestCase> tests;
  return tests;
}

/// Registering happens in this type's constructor, so declaring one at namespace
/// scope registers the test before main() runs.
struct Registrar {
  Registrar(const char* suite, const char* name, void (*function)()) {
    registry().push_back(TestCase{suite, name, function});
  }
};

/// Incremented by a failing check; read by the runner.
inline int& failureCount() {
  static int failures = 0;
  return failures;
}

inline void reportFailure(const char* file, int line, const std::string& message) {
  ++failureCount();
  std::cerr << "  FAIL " << file << ":" << line << "\n       " << message << "\n";
}

/// Compares two doubles with both a relative and an absolute tolerance.
///
/// Never compare floating-point results with ==. 0.1 + 0.2 != 0.3 in binary
/// floating point, and an LU solve accumulates far more rounding than that. The
/// absolute term matters because a relative tolerance is meaningless near zero,
/// which is exactly where a ground-referenced node voltage sits.
inline bool nearlyEqual(double a, double b, double relTol = 1e-9,
                        double absTol = 1e-12) {
  const double diff = std::fabs(a - b);
  if (diff <= absTol) {
    return true;
  }
  return diff <= relTol * std::fmax(std::fabs(a), std::fabs(b));
}

int runAll(const std::string& binaryName);

}  // namespace minispice::testing

// ---------------------------------------------------------------------------
// Macros. Macros are a last resort in C++, but a test framework is one of the
// few legitimate uses: only a macro can capture __FILE__, __LINE__ and the
// source text of the expression being checked.
// ---------------------------------------------------------------------------

/// Defines and registers a test. Usage:
///     TEST(Resistor, StampsConductance) { ... }
#define TEST(suite, name)                                                     \
  static void test_##suite##_##name();                                        \
  static const ::minispice::testing::Registrar registrar_##suite##_##name(    \
      #suite, #name, &test_##suite##_##name);                                 \
  static void test_##suite##_##name()
// The ## operator pastes tokens together, so TEST(Matrix, Zero) generates a
// function called test_Matrix_Zero. The # operator stringifies, turning the
// bare token Matrix into "Matrix".

#define CHECK(condition)                                                      \
  do {                                                                        \
    if (!(condition)) {                                                       \
      ::minispice::testing::reportFailure(__FILE__, __LINE__,                 \
                                          "expected: " #condition);           \
    }                                                                         \
  } while (false)
// The do/while(false) wrapper makes the macro behave like a single statement,
// so `if (x) CHECK(y); else ...` compiles. Without it the trailing semicolon
// would break the else branch. This is the standard multi-statement macro idiom.

#define CHECK_EQ(actual, expected)                                            \
  do {                                                                        \
    const auto checkActual_ = (actual);                                       \
    const auto checkExpected_ = (expected);                                   \
    if (!(checkActual_ == checkExpected_)) {                                  \
      std::ostringstream checkMsg_;                                           \
      checkMsg_ << #actual " == " #expected "\n         actual:   "           \
                << checkActual_ << "\n         expected: " << checkExpected_; \
      ::minispice::testing::reportFailure(__FILE__, __LINE__, checkMsg_.str());\
    }                                                                         \
  } while (false)

#define CHECK_NEAR(actual, expected, tol)                                     \
  do {                                                                        \
    const double checkActual_ = (actual);                                     \
    const double checkExpected_ = (expected);                                 \
    if (std::fabs(checkActual_ - checkExpected_) > (tol)) {                   \
      std::ostringstream checkMsg_;                                           \
      checkMsg_ << #actual " ~= " #expected "\n         actual:   "           \
                << checkActual_ << "\n         expected: " << checkExpected_  \
                << "\n         tolerance: " << (tol);                         \
      ::minispice::testing::reportFailure(__FILE__, __LINE__, checkMsg_.str());\
    }                                                                         \
  } while (false)

/// Asserts that `expression` throws an exception of type `exceptionType`.
#define CHECK_THROWS_AS(expression, exceptionType)                            \
  do {                                                                        \
    bool threw_ = false;                                                      \
    try {                                                                     \
      (void)(expression);                                                     \
    } catch (const exceptionType&) {                                          \
      threw_ = true;                                                          \
    } catch (...) {                                                           \
      ::minispice::testing::reportFailure(                                    \
          __FILE__, __LINE__,                                                 \
          #expression " threw the wrong exception type (wanted " #exceptionType ")"); \
      threw_ = true;                                                          \
    }                                                                         \
    if (!threw_) {                                                            \
      ::minispice::testing::reportFailure(                                    \
          __FILE__, __LINE__, #expression " did not throw " #exceptionType);  \
    }                                                                         \
  } while (false)
