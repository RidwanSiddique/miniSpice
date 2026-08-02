#include "minispice/LinearSolver.h"

#include <cmath>
#include <numeric>
#include <sstream>
#include <utility>

namespace minispice {

LuDecomposition::LuDecomposition(const Matrix& a, double pivotTol)
    : lu_(a), perm_(a.rows()) {
  if (!a.isSquare()) {
    throw std::invalid_argument("LuDecomposition: matrix must be square");
  }
  const std::size_t n = lu_.rows();

  // perm_ starts as the identity permutation 0, 1, 2, ...
  std::iota(perm_.begin(), perm_.end(), std::size_t{0});

  // ---- Doolittle LU with partial pivoting -------------------------------
  // For each column k we pick the largest-magnitude candidate pivot from rows
  // k..n-1 and swap it into position. Partial pivoting is not optional: without
  // it, a perfectly well-conditioned circuit matrix can produce garbage when a
  // tiny pivot amplifies rounding error. MNA matrices routinely have a
  // structural zero on the diagonal (the voltage-source constraint rows have
  // zero self-conductance), so the very first circuit you simulate would fail
  // without pivoting.
  for (std::size_t k = 0; k < n; ++k) {
    std::size_t pivotRow = k;
    double pivotMag = std::fabs(lu_(k, k));
    for (std::size_t r = k + 1; r < n; ++r) {
      const double mag = std::fabs(lu_(r, k));
      if (mag > pivotMag) {
        pivotMag = mag;
        pivotRow = r;
      }
    }

    if (pivotMag < pivotTol) {
      std::ostringstream msg;
      msg << "matrix is singular at column " << k
          << " (largest available pivot magnitude " << pivotMag << "). "
          << "In a circuit this usually means a node has no DC path to ground, "
          << "or two voltage sources are connected in parallel.";
      throw SingularMatrixError(msg.str());
    }

    if (pivotRow != k) {
      for (std::size_t c = 0; c < n; ++c) {
        std::swap(lu_(pivotRow, c), lu_(k, c));
      }
      std::swap(perm_[pivotRow], perm_[k]);
      ++swaps_;
    }

    // Eliminate below the pivot. The multiplier is stored in place, in the
    // slot it just zeroed - that slot is exactly where L wants it.
    const double pivot = lu_(k, k);
    for (std::size_t r = k + 1; r < n; ++r) {
      const double multiplier = lu_(r, k) / pivot;
      lu_(r, k) = multiplier;
      for (std::size_t c = k + 1; c < n; ++c) {
        lu_(r, c) -= multiplier * lu_(k, c);
      }
      // This inner loop is the O(n^3) heart of the whole simulator. When you
      // profile in Layer 3, this is the line perf will point at, and replacing
      // it with a sparse traversal is where the speedup comes from.
    }
  }
}

std::vector<double> LuDecomposition::solve(const std::vector<double>& b) const {
  const std::size_t n = lu_.rows();
  if (b.size() != n) {
    throw std::invalid_argument("LuDecomposition::solve: dimension mismatch");
  }

  // Apply the same row permutation to b that we applied to A.
  std::vector<double> y(n);
  for (std::size_t i = 0; i < n; ++i) {
    y[i] = b[perm_[i]];
  }

  // Forward substitution: solve L*y = P*b. L has an implicit unit diagonal.
  for (std::size_t i = 1; i < n; ++i) {
    double sum = y[i];
    for (std::size_t j = 0; j < i; ++j) {
      sum -= lu_(i, j) * y[j];
    }
    y[i] = sum;
  }

  // Back substitution: solve U*x = y.
  std::vector<double> x(n);
  for (std::size_t ii = n; ii-- > 0;) {
    // `ii-- > 0` is the idiomatic way to count down over an unsigned type.
    // Writing `for (std::size_t i = n - 1; i >= 0; --i)` is an infinite loop,
    // because an unsigned value is never negative. This is one of the most
    // common bugs in C++ code that mixes size_t with reverse iteration.
    double sum = y[ii];
    for (std::size_t j = ii + 1; j < n; ++j) {
      sum -= lu_(ii, j) * x[j];
    }
    x[ii] = sum / lu_(ii, ii);
  }
  return x;
}

double LuDecomposition::determinant() const {
  double det = (swaps_ % 2 == 0) ? 1.0 : -1.0;
  for (std::size_t i = 0; i < lu_.rows(); ++i) {
    det *= lu_(i, i);
  }
  return det;
}

std::vector<double> solveLinearSystem(const Matrix& a,
                                      const std::vector<double>& b) {
  return LuDecomposition(a).solve(b);
}

}  // namespace minispice
