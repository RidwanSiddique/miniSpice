/// \file Capacitor.h
#pragma once

#include "minispice/Device.h"

namespace minispice {

/// An ideal linear capacitor.
///
/// Netlist syntax:  Cname n+ n- value
/// Example:         C1 out 0 1u
///
/// At a DC operating point a capacitor is an open circuit: i = C dv/dt, and
/// dv/dt is zero by the definition of "operating point". So stamp() deliberately
/// does nothing in Layer 1. The class still exists and still parses, because
/// Layer 2's transient analysis stamps it as a conductance C/h in parallel with
/// a current source carrying the history term - and at that point the only
/// change needed here is a real body for stamp().
class Capacitor final : public TwoTerminalDevice {
public:
  Capacitor(std::string name, NodeIndex nodePlus, NodeIndex nodeMinus,
            double capacitanceFarads);

  void stamp(MnaSystem& system) const override;

  std::string typeName() const override { return "C"; }

  double capacitance() const noexcept { return capacitance_; }

  /// Initial condition from an IC= specification, in volts. Unused at DC.
  double initialVoltage() const noexcept { return initialVoltage_; }
  void setInitialVoltage(double volts) noexcept { initialVoltage_ = volts; }

private:
  double capacitance_;
  double initialVoltage_ = 0.0;
};

}  // namespace minispice
