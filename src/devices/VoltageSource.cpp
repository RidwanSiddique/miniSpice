#include "minispice/devices/VoltageSource.h"

#include <utility>

namespace minispice {

VoltageSource::VoltageSource(std::string name, NodeIndex nodePlus,
                             NodeIndex nodeMinus, double volts)
    : TwoTerminalDevice(std::move(name), nodePlus, nodeMinus), voltage_(volts) {}

void VoltageSource::stamp(MnaSystem& system) const {
  const std::size_t k = system.branchRow(branch_);

  // KCL contribution: the branch current appears in the two node rows.
  system.addToMatrix(nodePlus(), k, 1.0);
  system.addToMatrix(nodeMinus(), k, -1.0);

  // Branch constraint row: v(n+) - v(n-) = V.
  system.addToMatrix(k, nodePlus(), 1.0);
  system.addToMatrix(k, nodeMinus(), -1.0);
  system.addToRhs(k, voltage_);

  // Note the symmetry: the constraint row is the transpose of the KCL column.
  // That is not a coincidence - it falls out of the incidence matrix, and it is
  // why MNA matrices are symmetric in structure even when they are not
  // symmetric in value. Layer 3's ordering algorithm exploits that structure.
}

}  // namespace minispice
