#include "minispice/Matrix.h"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <ostream>
#include <stdexcept>

namespace minispice {

Matrix::Matrix(std::size_t rows, std::size_t cols)
    : rows_(rows), cols_(cols), storage_(rows * cols, 0.0) {}
// That colon introduces a *member initializer list*. Members are constructed
// directly with these values. The alternative - assigning inside the body -
// would default-construct each member first and then overwrite it, which for a
// std::vector means allocating twice. Always prefer the initializer list, and
// list members in declaration order (the compiler initialises them in that
// order regardless of what you write, and -Wall warns if the two disagree).

Matrix::Matrix(std::size_t n) : Matrix(n, n) {}
// A *delegating constructor*: it forwards to the two-argument version rather
// than duplicating its body.

double& Matrix::operator()(std::size_t r, std::size_t c) {
  return storage_[r * cols_ + c];
}

double Matrix::operator()(std::size_t r, std::size_t c) const {
  return storage_[r * cols_ + c];
}

double& Matrix::at(std::size_t r, std::size_t c) {
  if (r >= rows_ || c >= cols_) {
    throw std::out_of_range("Matrix::at: index out of range");
  }
  return storage_[r * cols_ + c];
}

double Matrix::at(std::size_t r, std::size_t c) const {
  if (r >= rows_ || c >= cols_) {
    throw std::out_of_range("Matrix::at: index out of range");
  }
  return storage_[r * cols_ + c];
}

void Matrix::setZero() noexcept {
  // std::vector::assign overwrites in place; it does not free and reallocate
  // the buffer, which is exactly what we want between solver iterations.
  storage_.assign(storage_.size(), 0.0);
}

std::vector<double> Matrix::multiply(const std::vector<double>& x) const {
  if (x.size() != cols_) {
    throw std::invalid_argument("Matrix::multiply: dimension mismatch");
  }
  std::vector<double> y(rows_, 0.0);
  for (std::size_t r = 0; r < rows_; ++r) {
    double sum = 0.0;
    const double* row = storage_.data() + r * cols_;   // contiguous: cache friendly
    for (std::size_t c = 0; c < cols_; ++c) {
      sum += row[c] * x[c];
    }
    y[r] = sum;
  }
  return y;
  // Returning by value is not a copy here. The compiler elides it outright
  // (guaranteed copy elision since C++17), and even when it cannot, std::vector
  // has a move constructor that steals the buffer. Do not "optimise" this into
  // an out-parameter.
}

double Matrix::maxAbsDiff(const Matrix& other) const {
  if (rows_ != other.rows_ || cols_ != other.cols_) {
    throw std::invalid_argument("Matrix::maxAbsDiff: dimension mismatch");
  }
  double worst = 0.0;
  for (std::size_t i = 0; i < storage_.size(); ++i) {
    worst = std::max(worst, std::fabs(storage_[i] - other.storage_[i]));
  }
  return worst;
}

std::ostream& operator<<(std::ostream& os, const Matrix& m) {
  const std::streamsize oldPrecision = os.precision();
  os << std::fixed << std::setprecision(6);
  for (std::size_t r = 0; r < m.rows(); ++r) {
    os << "  [";
    for (std::size_t c = 0; c < m.cols(); ++c) {
      os << std::setw(13) << m(r, c);
    }
    os << " ]\n";
  }
  os.precision(oldPrecision);
  os.unsetf(std::ios_base::fixed);
  return os;
}

}  // namespace minispice
