/// \file CurrentSource.h
#pragma once

#include "minispice/Device.h"

namespace minispice {

/// An independent DC current source.
///
/// Netlist syntax:  Iname n+ n- [DC] value
/// Example:         I1 0 out DC 1m
///
/// SPICE convention: positive current flows *into* n+, through the source, and
/// out of n-. So `I1 0 out 1m` pushes 1 mA out of node `out` into ground, i.e.
/// it sinks current from `out`. Getting this backwards is the classic first-day
/// SPICE mistake, which is why there is a unit test pinning it down.
///
/// A current source needs no extra unknown: its current is known, so it lands
/// entirely on the right-hand side.
class CurrentSource final : public TwoTerminalDevice {
public:
  CurrentSource(std::string name, NodeIndex nodePlus, NodeIndex nodeMinus,
                double amps);

  void stamp(MnaSystem& system) const override;

  std::string typeName() const override { return "I"; }

  double current() const noexcept { return current_; }

private:
  double current_;
};

}  // namespace minispice
