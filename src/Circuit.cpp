#include "minispice/Circuit.h"

#include <stdexcept>
#include <utility>

namespace minispice {

void Circuit::addDevice(std::unique_ptr<Device> device) {
  if (device == nullptr) {
    throw std::invalid_argument("Circuit::addDevice: null device");
  }

  // Hand out branch indices in the order devices are added, so the branch rows
  // of the matrix appear in netlist order. Deterministic ordering is what makes
  // the golden-matrix tests reproducible.
  const std::size_t extra = device->extraUnknownCount();
  if (extra > 0) {
    device->assignBranch(branchCount_);
    branchCount_ += extra;
  }

  devices_.push_back(std::move(device));
  // Without the std::move this would not compile: unique_ptr cannot be copied.
  // The compiler enforcing that is the point - ownership transfer is visible in
  // the source rather than something you have to remember.
}

MnaSystem Circuit::buildSystem() const {
  MnaSystem system(nodeCount(), branchCount_);
  stampInto(system);
  return system;
}

void Circuit::stampInto(MnaSystem& system) const {
  for (const std::unique_ptr<Device>& device : devices_) {
    device->stamp(system);
    // This is the payoff for the class hierarchy. One virtual call, no type
    // switch. The compiler looks up stamp() in the object's vtable at runtime
    // and lands in Resistor::stamp or VoltageSource::stamp as appropriate.
  }
}

}  // namespace minispice
