#include "minispice/MnaSystem.h"

#include <iomanip>
#include <ostream>
#include <stdexcept>

namespace minispice {

MnaSystem::MnaSystem(std::size_t nodeCount, std::size_t branchCount)
    : nodeCount_(nodeCount),
      branchCount_(branchCount),
      a_(nodeCount + branchCount),
      b_(nodeCount + branchCount, 0.0) {}

std::size_t MnaSystem::branchRow(BranchIndex b) const {
  if (b >= branchCount_) {
    throw std::out_of_range("MnaSystem::branchRow: branch index out of range");
  }
  return nodeCount_ + b;
}

void MnaSystem::addToMatrix(NodeIndex row, NodeIndex col, double value) {
  // The ground node has no row and no column: its voltage is fixed at zero, so
  // its KCL equation is redundant and its variable does not exist. Dropping
  // these writes is exactly equivalent to deleting the ground row and column
  // from the full incidence matrix.
  if (row == kGroundNode || col == kGroundNode) {
    return;
  }
  a_(row, col) += value;
}

void MnaSystem::addToRhs(NodeIndex row, double value) {
  if (row == kGroundNode) {
    return;
  }
  b_[row] += value;
}

void MnaSystem::addConductance(NodeIndex a, NodeIndex b, double g) {
  addToMatrix(a, a, g);
  addToMatrix(b, b, g);
  addToMatrix(a, b, -g);
  addToMatrix(b, a, -g);
}

void MnaSystem::addCurrent(NodeIndex from, NodeIndex to, double amps) {
  addToRhs(from, -amps);
  addToRhs(to, amps);
}

void MnaSystem::reset() noexcept {
  a_.setZero();
  b_.assign(b_.size(), 0.0);
}

std::ostream& operator<<(std::ostream& os, const MnaSystem& sys) {
  const Matrix& a = sys.matrix();
  const std::vector<double>& b = sys.rhs();
  os << std::fixed << std::setprecision(6);
  for (std::size_t r = 0; r < a.rows(); ++r) {
    os << "  [";
    for (std::size_t c = 0; c < a.cols(); ++c) {
      os << std::setw(13) << a(r, c);
    }
    os << " | " << std::setw(13) << b[r] << " ]\n";
  }
  os.unsetf(std::ios_base::fixed);
  return os;
}

}  // namespace minispice
