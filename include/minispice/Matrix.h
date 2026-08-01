/// \file Matrix.h
/// \brief A small dense, row-major matrix of doubles.
///
/// Layer 1 uses a dense matrix so that the linear algebra stays easy to read.
/// Layer 3 replaces the storage with compressed sparse row (CSR) format behind
/// this same interface; keeping the public API narrow now is what makes that
/// swap cheap later.
#pragma once   // "only include the contents of this file once per translation
               // unit". Every header needs this (or an old-style include guard)
               // or you get duplicate-definition errors.

#include <cstddef>   // std::size_t
#include <iosfwd>    // forward declarations of std::ostream, no heavy include
#include <vector>

namespace minispice {

/// A dense matrix stored row-major: element (r, c) lives at index r*cols + c.
///
/// Row-major matters for performance. Walking a row touches contiguous memory
/// and is cache friendly; walking a column jumps by `cols` doubles each step
/// and thrashes the cache. Every loop in LinearSolver is written to walk rows.
class Matrix {
public:
  /// Constructs a rows x cols matrix filled with zeros.
  Matrix(std::size_t rows, std::size_t cols);

  /// Constructs a square n x n matrix filled with zeros.
  explicit Matrix(std::size_t n);
  // `explicit` blocks implicit conversion. Without it, a function taking a
  // Matrix could be called with a bare integer and the compiler would silently
  // build a matrix for you. Single-argument constructors should be explicit
  // unless you have a specific reason otherwise.

  std::size_t rows() const noexcept { return rows_; }
  std::size_t cols() const noexcept { return cols_; }
  bool isSquare() const noexcept { return rows_ == cols_; }

  /// Element access. Two overloads:
  ///   - the non-const one returns a reference you can assign through,
  ///   - the const one returns a value and may be called on a const Matrix.
  ///
  /// The trailing `const` says "this function does not modify the object".
  /// Marking everything that can be const is not decoration: it is what lets
  /// callers pass `const Matrix&` and lets the compiler catch accidental writes.
  double& operator()(std::size_t r, std::size_t c);
  double operator()(std::size_t r, std::size_t c) const;

  /// Bounds-checked access. operator() is unchecked in release builds because
  /// it sits in the solver's hot loop; use at() when you want the check.
  double& at(std::size_t r, std::size_t c);
  double at(std::size_t r, std::size_t c) const;

  /// Sets every element to zero without releasing the memory. Reused between
  /// Newton-Raphson iterations in Layer 2, where reallocating every iteration
  /// would dominate the runtime.
  void setZero() noexcept;

  /// Matrix-vector product, y = A * x. Throws std::invalid_argument on a
  /// dimension mismatch.
  std::vector<double> multiply(const std::vector<double>& x) const;

  /// Largest absolute difference between corresponding elements. Used by tests,
  /// where exact floating-point equality is the wrong question to ask.
  double maxAbsDiff(const Matrix& other) const;

  /// Pointer to the underlying contiguous buffer. Handy for profiling and for
  /// handing the data to a BLAS routine later.
  const double* data() const noexcept { return storage_.data(); }

private:
  std::size_t rows_;
  std::size_t cols_;
  std::vector<double> storage_;   ///< rows_ * cols_ elements, row-major.
};

/// Stream insertion, so `std::cout << m` works. Declared as a free function
/// rather than a member because the left operand is the stream, not the Matrix.
std::ostream& operator<<(std::ostream& os, const Matrix& m);

}  // namespace minispice
