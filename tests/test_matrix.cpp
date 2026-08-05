/// \file test_matrix.cpp
/// \brief Unit tests for the dense Matrix container.
#include <stdexcept>

#include "TestFramework.h"
#include "minispice/Matrix.h"

using minispice::Matrix;

TEST(Matrix, IsZeroInitialised) {
  const Matrix m(3, 4);
  CHECK_EQ(m.rows(), std::size_t{3});
  CHECK_EQ(m.cols(), std::size_t{4});
  for (std::size_t r = 0; r < m.rows(); ++r) {
    for (std::size_t c = 0; c < m.cols(); ++c) {
      CHECK_NEAR(m(r, c), 0.0, 0.0);
    }
  }
}

TEST(Matrix, SquareConstructor) {
  const Matrix m(5);
  CHECK(m.isSquare());
  CHECK_EQ(m.rows(), std::size_t{5});
  CHECK_EQ(m.cols(), std::size_t{5});
}

TEST(Matrix, ElementAccessRoundTrips) {
  Matrix m(2, 3);
  m(0, 0) = 1.5;
  m(1, 2) = -4.25;
  CHECK_NEAR(m(0, 0), 1.5, 0.0);
  CHECK_NEAR(m(1, 2), -4.25, 0.0);
  CHECK_NEAR(m(0, 1), 0.0, 0.0);
}

TEST(Matrix, IsStoredRowMajor) {
  // Row-major means element (1, 0) of a 2x3 matrix sits at flat index 3.
  // Pinning this down matters: the solver's inner loops assume it, and Layer 3
  // will assume it again when laying out CSR arrays.
  Matrix m(2, 3);
  m(1, 0) = 7.0;
  CHECK_NEAR(m.data()[3], 7.0, 0.0);
}

TEST(Matrix, AtRejectsOutOfRange) {
  Matrix m(2, 2);
  CHECK_THROWS_AS(m.at(2, 0), std::out_of_range);
  CHECK_THROWS_AS(m.at(0, 2), std::out_of_range);
}

TEST(Matrix, SetZeroClearsEverything) {
  Matrix m(2, 2);
  m(0, 0) = 1.0;
  m(1, 1) = 2.0;
  m.setZero();
  CHECK_NEAR(m(0, 0), 0.0, 0.0);
  CHECK_NEAR(m(1, 1), 0.0, 0.0);
}

TEST(Matrix, MultipliesVector) {
  Matrix m(2, 3);
  m(0, 0) = 1.0; m(0, 1) = 2.0; m(0, 2) = 3.0;
  m(1, 0) = 4.0; m(1, 1) = 5.0; m(1, 2) = 6.0;

  const std::vector<double> x{1.0, 0.0, -1.0};
  const std::vector<double> y = m.multiply(x);

  CHECK_EQ(y.size(), std::size_t{2});
  CHECK_NEAR(y[0], -2.0, 1e-12);   // 1 - 3
  CHECK_NEAR(y[1], -2.0, 1e-12);   // 4 - 6
}

TEST(Matrix, MultiplyRejectsDimensionMismatch) {
  const Matrix m(2, 3);
  const std::vector<double> x{1.0, 2.0};
  CHECK_THROWS_AS(m.multiply(x), std::invalid_argument);
}
