/// \file DcAnalysis.h
/// \brief DC operating-point analysis: build the MNA system, solve it once,
///        and label the results.
#pragma once

#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "minispice/Circuit.h"

namespace minispice {

/// The labelled result of a DC solve.
///
/// The raw solution vector is kept alongside the named views because Layer 2's
/// Newton iteration wants the vector and a human wants the names.
class DcSolution {
public:
  /// Node voltages in node-index order, as (name, volts) pairs.
  const std::vector<std::pair<std::string, double>>& nodeVoltages() const noexcept {
    return nodeVoltages_;
  }

  /// Branch currents in netlist order, as (device name, amps) pairs.
  /// Sign convention: positive means current flowing into the device's n+
  /// terminal from the external circuit, so a source delivering power reads
  /// negative. See VoltageSource.h.
  const std::vector<std::pair<std::string, double>>& branchCurrents() const noexcept {
    return branchCurrents_;
  }

  /// Voltage at a named node. Ground names return 0.
  /// \throws std::out_of_range if the node is not in the circuit.
  double voltage(const std::string& nodeName) const;

  /// Current through a named voltage source.
  /// \throws std::out_of_range if there is no such source.
  double current(const std::string& deviceName) const;

  /// The unknown vector exactly as the solver produced it.
  const std::vector<double>& raw() const noexcept { return raw_; }

private:
  friend DcSolution solveOperatingPoint(const Circuit&, double);
  // `friend` grants that one function access to the private members so it can
  // build a solution, while everyone else gets the read-only interface above.
  // Used sparingly it is better than making the setters public.

  std::vector<double> raw_;
  std::vector<std::pair<std::string, double>> nodeVoltages_;
  std::vector<std::pair<std::string, double>> branchCurrents_;
  std::unordered_map<std::string, double> voltageByName_;
  std::unordered_map<std::string, double> currentByName_;
};

/// Computes the DC operating point.
///
/// The whole analysis is three lines: assemble, factor, substitute. Everything
/// that makes a real simulator hard - nonlinearity, time, sparsity - is layered
/// on top of exactly this.
///
/// \throws SingularMatrixError if the circuit is ill-posed.
DcSolution solveOperatingPoint(const Circuit& circuit,
                               double pivotTolerance = 1e-14);

}  // namespace minispice
