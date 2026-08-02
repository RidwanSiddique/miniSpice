/// \file MnaSystem.h
/// \brief The Modified Nodal Analysis system: matrix A, right-hand side b, and
///        the stamping primitives devices use to fill them in.
///
/// ## What MNA actually is
///
/// Plain nodal analysis writes one KCL equation per node: the currents leaving
/// a node sum to zero. That works for resistors and current sources, whose
/// current is a function of the node voltages. It breaks for an ideal voltage
/// source, whose current is whatever the rest of the circuit demands.
///
/// MNA's fix is to make that unknown current an unknown of the system. For a
/// circuit with N non-ground nodes and M voltage sources, the unknown vector is
///
///     x = [ v_1 ... v_N | i_1 ... i_M ]^T
///
/// giving an (N+M) x (N+M) system. Rows 0..N-1 are KCL at each node. Rows
/// N..N+M-1 are the branch constraints v(+) - v(-) = V.
#pragma once

#include <cstddef>
#include <iosfwd>
#include <vector>

#include "minispice/Matrix.h"
#include "minispice/Types.h"

namespace minispice {

/// Owns the linear system and exposes the small set of operations a device
/// stamp is allowed to perform.
///
/// Devices never touch the matrix directly. Everything goes through these four
/// methods, which is what makes the ground-node check impossible to forget and
/// what will let Layer 3 swap in sparse storage without editing a single device.
class MnaSystem {
public:
  /// \param nodeCount   number of non-ground nodes.
  /// \param branchCount number of extra current unknowns.
  MnaSystem(std::size_t nodeCount, std::size_t branchCount);

  std::size_t nodeCount() const noexcept { return nodeCount_; }
  std::size_t branchCount() const noexcept { return branchCount_; }
  std::size_t size() const noexcept { return nodeCount_ + branchCount_; }

  /// Matrix row occupied by branch current `b`.
  std::size_t branchRow(BranchIndex b) const;

  /// A(row, col) += value. Silently ignores writes involving kGroundNode.
  void addToMatrix(NodeIndex row, NodeIndex col, double value);

  /// b(row) += value. Silently ignores kGroundNode.
  void addToRhs(NodeIndex row, double value);

  /// Stamps a conductance g between nodes a and b:
  ///
  ///     A(a,a) += g   A(a,b) -= g
  ///     A(b,a) -= g   A(b,b) += g
  ///
  /// The signs come straight from KCL. The current leaving node a through the
  /// conductance is g*(v_a - v_b), so v_a appears with +g in a's own row and
  /// v_b appears with -g. Node b sees the same current arriving, hence the
  /// mirrored signs. Every linear two-terminal element in a SPICE simulator is
  /// some variation on this four-element pattern.
  void addConductance(NodeIndex a, NodeIndex b, double g);

  /// Stamps a current of `amps` flowing from node `from` to node `to` through
  /// the element. That current leaves `from` and enters `to`, and since the RHS
  /// holds currents *entering* each node, `from` gets -amps and `to` gets +amps.
  void addCurrent(NodeIndex from, NodeIndex to, double amps);

  const Matrix& matrix() const noexcept { return a_; }
  const std::vector<double>& rhs() const noexcept { return b_; }

  /// Zeroes both A and b while keeping the allocated memory. Layer 2 calls this
  /// at the top of every Newton-Raphson iteration.
  void reset() noexcept;

private:
  std::size_t nodeCount_;
  std::size_t branchCount_;
  Matrix a_;
  std::vector<double> b_;
};

/// Prints the system in the "A | b" layout used in textbooks. Invaluable when a
/// stamp is wrong and you want to compare against a hand-derived matrix.
std::ostream& operator<<(std::ostream& os, const MnaSystem& sys);

}  // namespace minispice
