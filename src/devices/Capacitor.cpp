#include "minispice/devices/Capacitor.h"

#include <stdexcept>
#include <utility>

namespace minispice {

Capacitor::Capacitor(std::string name, NodeIndex nodePlus, NodeIndex nodeMinus,
                     double capacitanceFarads)
    : TwoTerminalDevice(std::move(name), nodePlus, nodeMinus),
      capacitance_(capacitanceFarads) {
  if (capacitanceFarads <= 0.0) {
    throw std::invalid_argument("capacitor '" + this->name() +
                                "' has non-positive capacitance");
  }
}

void Capacitor::stamp(MnaSystem& system) const {
  // Open circuit at DC. Cast to void so -Wunused-parameter stays quiet without
  // dropping the parameter name from the signature.
  static_cast<void>(system);
}

}  // namespace minispice
