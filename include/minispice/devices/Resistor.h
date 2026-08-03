/// \file Resistor.h
#pragma once

#include "minispice/Device.h"

namespace minispice {

/// An ideal linear resistor.
///
/// Netlist syntax:  Rname n+ n- value
/// Example:         R1 in out 10k
class Resistor final : public TwoTerminalDevice {
  // `final` says no one may derive from Resistor. It documents intent and lets
  // the compiler devirtualise calls when it can prove the static type.
public:
  /// \throws std::invalid_argument if resistance is zero or negative. A zero
  ///         resistor is an infinite conductance, which makes the matrix
  ///         singular; SPICE users are expected to write a 0 V voltage source
  ///         instead, which MNA handles exactly.
  Resistor(std::string name, NodeIndex nodePlus, NodeIndex nodeMinus,
           double resistanceOhms);

  void stamp(MnaSystem& system) const override;
  // `override` is not optional style. If the base signature ever changes, this
  // keyword turns a silent "you accidentally declared a new function that is
  // never called" bug into a compile error.

  std::string typeName() const override { return "R"; }

  double resistance() const noexcept { return resistance_; }
  double conductance() const noexcept { return 1.0 / resistance_; }

private:
  double resistance_;
};

}  // namespace minispice
