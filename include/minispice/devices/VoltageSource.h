/// \file VoltageSource.h
#pragma once

#include "minispice/Device.h"

namespace minispice {

/// An independent DC voltage source - the element that forces us into *modified*
/// nodal analysis rather than plain nodal analysis.
///
/// Netlist syntax:  Vname n+ n- [DC] value
/// Example:         V1 in 0 DC 5
///
/// ## The stamp, derived
///
/// Let i be the current flowing through the source from n+ to n- inside the
/// device. Two facts must go into the matrix:
///
///   1. KCL. That current leaves n+ and enters n-, so i appears with +1 in the
///      row for n+ and -1 in the row for n-.
///   2. The branch constraint, in its own new row: v(n+) - v(n-) = V.
///
/// Together:
///
///        ...  v+   v-    i        rhs
///   n+ [       .    .   +1  ]      .
///   n- [       .    .   -1  ]      .
///   k  [      +1   -1    0  ]      V
///
/// The zero on that new diagonal is why partial pivoting in the LU solver is
/// mandatory rather than a refinement.
///
/// ## Sign convention for the reported current
///
/// i is positive when current flows *into* n+ from the external circuit. A
/// source delivering power therefore reports a negative current. Real SPICE
/// does the same thing, and it surprises everyone once.
class VoltageSource final : public TwoTerminalDevice {
public:
  VoltageSource(std::string name, NodeIndex nodePlus, NodeIndex nodeMinus,
                double volts);

  void stamp(MnaSystem& system) const override;

  /// One extra unknown: the branch current.
  std::size_t extraUnknownCount() const override { return 1; }

  void assignBranch(BranchIndex first) override { branch_ = first; }

  std::string typeName() const override { return "V"; }

  double voltage() const noexcept { return voltage_; }
  BranchIndex branch() const noexcept { return branch_; }

private:
  double voltage_;
  BranchIndex branch_ = 0;
};

}  // namespace minispice
