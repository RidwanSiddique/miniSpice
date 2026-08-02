/// \file LinearSolver.h
/// \brief Dense LU decomposition with partial pivoting, and the corresponding
///        forward/back substitution solve.
///
/// Why LU and not Gaussian elimination written inline? Because in Layer 2 we
/// solve with the same matrix structure over and over inside Newton-Raphson,
/// and factoring once then substituting many times is the whole point.
#pragma once

#include <cstddef>
#include <stdexcept>
#include <string>
#include <vector>

#include "minispice/Matrix.h"

namespace minispice {

/// Thrown when the matrix has no unique solution.
///
/// In circuit terms this almost always means the netlist is ill-posed: a node
/// with no DC path to ground, two voltage sources shorted together, or a
/// dangling subcircuit. The message tries to say which row gave up.
class SingularMatrixError : public std::runtime_error {
public:
  explicit SingularMatrixError(const std::string& what)
      : std::runtime_error(what) {}
};
// Deriving from std::runtime_error rather than inventing our own type means
// callers who only care that "something went wrong" can catch std::exception,
// while callers who want to react specifically to a singular matrix can catch
// this. Exception types should form a hierarchy for exactly that reason.

/// The result of factoring a matrix A into P*A = L*U.
///
/// L and U are packed into a single matrix: U occupies the upper triangle
/// including the diagonal, L occupies the strict lower triangle (L's diagonal
/// is all ones and is not stored). This is the standard LAPACK layout and it
/// halves the memory traffic compared with keeping L and U separately.
class LuDecomposition {
public:
  /// Factors `a`. Throws SingularMatrixError if a pivot is numerically zero.
  /// \param a          the matrix to factor; must be square.
  /// \param pivotTol   a pivot smaller than this in magnitude is treated as zero.
  explicit LuDecomposition(const Matrix& a, double pivotTol = 1e-14);

  /// Solves A*x = b using the stored factorisation. O(n^2), versus O(n^3) for
  /// the factorisation itself.
  std::vector<double> solve(const std::vector<double>& b) const;

  /// Row permutation applied during pivoting: row i of the factored matrix came
  /// from row perm()[i] of the original.
  const std::vector<std::size_t>& perm() const noexcept { return perm_; }

  /// Number of row swaps performed. determinant() uses its parity.
  std::size_t swapCount() const noexcept { return swaps_; }

  /// Determinant of the original matrix, from the product of U's diagonal.
  double determinant() const;

  std::size_t size() const noexcept { return lu_.rows(); }

private:
  Matrix lu_;                      ///< packed L and U.
  std::vector<std::size_t> perm_;  ///< row permutation.
  std::size_t swaps_ = 0;
};

/// Convenience wrapper: factor and solve in one step. Use this when you only
/// need a single right-hand side; hold an LuDecomposition when you need many.
std::vector<double> solveLinearSystem(const Matrix& a,
                                      const std::vector<double>& b);

}  // namespace minispice
