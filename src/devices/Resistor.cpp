#include "minispice/devices/Resistor.h"

#include <stdexcept>
#include <utility>

namespace minispice {

Resistor::Resistor(std::string name, NodeIndex nodePlus, NodeIndex nodeMinus,
                   double resistanceOhms)
    : TwoTerminalDevice(std::move(name), nodePlus, nodeMinus),
      resistance_(resistanceOhms) {
  if (resistanceOhms <= 0.0) {
    throw std::invalid_argument(
        "resistor '" + this->name() +
        "' has non-positive resistance; use a 0 V source to model a short");
  }
}

void Resistor::stamp(MnaSystem& system) const {
  // Ohm's law in conductance form: i = g * (v+ - v-). One line, because the
  // four-element sign pattern lives in MnaSystem where it is tested once.
  system.addConductance(nodePlus(), nodeMinus(), conductance());
}

}  // namespace minispice
