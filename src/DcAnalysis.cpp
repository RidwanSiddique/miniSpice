#include "minispice/DcAnalysis.h"

#include <stdexcept>

#include "minispice/LinearSolver.h"
#include "minispice/NodeMap.h"
#include "minispice/StringUtil.h"
#include "minispice/devices/VoltageSource.h"

namespace minispice {

double DcSolution::voltage(const std::string& nodeName) const {
  if (NodeMap::isGroundName(nodeName)) {
    return 0.0;
  }
  const auto it = voltageByName_.find(toLowerCopy(nodeName));
  if (it == voltageByName_.end()) {
    throw std::out_of_range("no node named '" + nodeName + "' in the solution");
  }
  return it->second;
}

double DcSolution::current(const std::string& deviceName) const {
  const auto it = currentByName_.find(toLowerCopy(deviceName));
  if (it == currentByName_.end()) {
    throw std::out_of_range("no branch current for device '" + deviceName + "'");
  }
  return it->second;
}

DcSolution solveOperatingPoint(const Circuit& circuit, double pivotTolerance) {
  // 1. Assemble.
  const MnaSystem system = circuit.buildSystem();

  // 2. Factor and 3. substitute.
  const LuDecomposition lu(system.matrix(), pivotTolerance);
  std::vector<double> x = lu.solve(system.rhs());

  // Label the results.
  DcSolution solution;
  solution.raw_ = x;

  const NodeMap& nodes = circuit.nodes();
  solution.nodeVoltages_.reserve(nodes.size());
  for (NodeIndex i = 0; i < nodes.size(); ++i) {
    const std::string& name = nodes.nameOf(i);
    solution.nodeVoltages_.emplace_back(name, x[i]);
    solution.voltageByName_.emplace(toLowerCopy(name), x[i]);
  }

  for (const std::unique_ptr<Device>& device : circuit.devices()) {
    if (device->extraUnknownCount() == 0) {
      continue;
    }
    // Branch rows follow the node rows, in the order Circuit handed them out.
    // We recover the index by asking the system for the row, which keeps the
    // layout knowledge in one place.
    const auto* source = dynamic_cast<const VoltageSource*>(device.get());
    if (source == nullptr) {
      continue;
    }
    const std::size_t row = system.branchRow(source->branch());
    solution.branchCurrents_.emplace_back(device->name(), x[row]);
    solution.currentByName_.emplace(toLowerCopy(device->name()), x[row]);
  }

  return solution;
}

}  // namespace minispice
