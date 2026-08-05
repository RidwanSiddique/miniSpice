/// \file test_solver.cpp
/// \brief Unit tests for LU decomposition and the linear solve.
#include <cmath>
#include <stdexcept>

#include "TestFramework.h"
#include "minispice/LinearSolver.h"

using minispice::LuDecomposition;
using minispice::Matrix;
using minispice::SingularMatrixError;
using minispice::solveLinearSystem;

namespace {

/// Builds the 3x3 system used by several tests:
///
///     [  2   1   1 ] [x]   [ 5]
///     [  4  -6   0 ] [y] = [-2]
///     [ -2   7   2 ] [z]   [ 9]
///
/// whose exact solution is (1, 1, 2) and whose determinant is -16. Both were
/// worked out by hand, which is the point: the test knows the right answer
/// independently of the code under test.
Matrix makeReferenceMatrix() {
  Matrix a(3);
  a(0, 0) =  2.0; a(0, 1) =  1.0; a(0, 2) = 1.0;
  a(1, 0) =  4.0; a(1, 1) = -6.0; a(1, 2) = 0.0;
  a(2, 0) = -2.0; a(2, 1) =  7.0; a(2, 2) = 2.0;
  return a;
}

}  // namespace

TEST(Solver, SolvesReferenceSystem) {
  const Matrix a = makeReferenceMatrix();
  const std::vector<double> b{5.0, -2.0, 9.0};
  const std::vector<double> x = solveLinearSystem(a, b);

  CHECK_EQ(x.size(), std::size_t{3});
  CHECK_NEAR(x[0], 1.0, 1e-12);
  CHECK_NEAR(x[1], 1.0, 1e-12);
  CHECK_NEAR(x[2], 2.0, 1e-12);
}

TEST(Solver, ComputesDeterminant) {
  const LuDecomposition lu(makeReferenceMatrix());
  CHECK_NEAR(lu.determinant(), -16.0, 1e-12);
}

TEST(Solver, ResidualIsSmall) {
  // The strongest general check on a linear solver: substitute the answer back
  // and confirm A*x - b is at the level of rounding error. This catches bugs
  // that a single hand-computed case would miss.
  const Matrix a = makeReferenceMatrix();
  const std::vector<double> b{5.0, -2.0, 9.0};
  const std::vector<double> x = solveLinearSystem(a, b);
  const std::vector<double> ax = a.multiply(x);

  for (std::size_t i = 0; i < b.size(); ++i) {
    CHECK_NEAR(ax[i] - b[i], 0.0, 1e-12);
  }
}

TEST(Solver, HandlesZeroDiagonalViaPivoting) {
  // Without partial pivoting this divides by zero on the very first step.
  // MNA matrices have structural zeros on the diagonal for every voltage
  // source, so this case is the rule, not an edge case.
  Matrix a(2);
  a(0, 0) = 0.0; a(0, 1) = 1.0;
  a(1, 0) = 1.0; a(1, 1) = 0.0;

  const std::vector<double> x = solveLinearSystem(a, {1.0, 2.0});
  CHECK_NEAR(x[0], 2.0, 1e-12);
  CHECK_NEAR(x[1], 1.0, 1e-12);
}

TEST(Solver, RejectsSingularMatrix) {
  Matrix a(2);
  a(0, 0) = 1.0; a(0, 1) = 2.0;
  a(1, 0) = 2.0; a(1, 1) = 4.0;   // second row is twice the first
  CHECK_THROWS_AS(solveLinearSystem(a, {1.0, 2.0}), SingularMatrixError);
}

TEST(Solver, RejectsNonSquareMatrix) {
  const Matrix a(2, 3);
  CHECK_THROWS_AS(LuDecomposition(a), std::invalid_argument);
}

TEST(Solver, RejectsRhsOfWrongLength) {
  const LuDecomposition lu(makeReferenceMatrix());
  CHECK_THROWS_AS(lu.solve({1.0, 2.0}), std::invalid_argument);
}

TEST(Solver, ReusesFactorisationForManyRightHandSides) {
  // The reason for exposing LuDecomposition rather than only the one-shot
  // helper: factoring is O(n^3), each extra solve is O(n^2).
  const LuDecomposition lu(makeReferenceMatrix());

  const std::vector<double> x1 = lu.solve({5.0, -2.0, 9.0});
  CHECK_NEAR(x1[0], 1.0, 1e-12);

  // A*(2,0,1) = (5, 8, -2)
  const std::vector<double> x2 = lu.solve({5.0, 8.0, -2.0});
  CHECK_NEAR(x2[0], 2.0, 1e-12);
  CHECK_NEAR(x2[1], 0.0, 1e-12);
  CHECK_NEAR(x2[2], 1.0, 1e-12);
}

TEST(Solver, ScalesToALargerSystem) {
  // A diagonally dominant tridiagonal system of size 50 with a known solution
  // x_i = 1 for all i. Constructed so the right-hand side is just the row sums.
  const std::size_t n = 50;
  Matrix a(n);
  for (std::size_t i = 0; i < n; ++i) {
    a(i, i) = 4.0;
    if (i > 0) { a(i, i - 1) = -1.0; }
    if (i + 1 < n) { a(i, i + 1) = -1.0; }
  }
  std::vector<double> b(n, 0.0);
  for (std::size_t i = 0; i < n; ++i) {
    double sum = 0.0;
    for (std::size_t j = 0; j < n; ++j) { sum += a(i, j); }
    b[i] = sum;
  }

  const std::vector<double> x = solveLinearSystem(a, b);
  for (std::size_t i = 0; i < n; ++i) {
    CHECK_NEAR(x[i], 1.0, 1e-10);
  }
}
